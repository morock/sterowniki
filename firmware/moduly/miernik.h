#pragma once
// =====================================================================
//  Test miernikiem prądu (v0.86): wykres, etapy i podsumowanie. Sama logika, test: narzedzia/test_miernik.cpp
//
//  Zwykłe liczenie Ah / Wh to licznik ze źródłem INA (licznik.h). Tu jest pojedynczy pomiar od - do:
//    wykres ma zawsze 240 punktów (najmniej, średnio, najwięcej); gdy brakuje miejsca, punkty łączą się po dwa,
//    etap zaczyna się przy skoku prądu utrzymanym przez 3 sekundy albo gdy badany moduł poda jego nazwę przez sieć.
//  Pamięć (ok. 4,5 kB) jest zajęta dopiero od startu testu do zamknięcia wyniku.
// =====================================================================
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include "pobor.h"

namespace kolaj {

// Badany moduł mówi, w którym jest etapie (synchro.h, S_ETAP). Bez podpisu: to tylko opis na wykresie.
struct SyncEtap {
  uint8_t etap = 0, karta = 0, przerwany = 0, zapas = 0;
  uint16_t sek = 0, lekki = 0, gleboki = 0, zapas2 = 0;
  uint32_t trwa = 0;  // ms od początku etapu
};
static_assert(sizeof(SyncEtap) == 16, "SyncEtap");

// Od etapu "bez Wi-Fi" badany moduł milczy, dlatego dalej liczy się plan z ostatniej wiadomości.
class PlanEtapow {
 public:
  static const int START = P_ILE, KONIEC = P_ILE + 1;
  char kto[24] = {};
  void wez(const SyncEtap &x, const char *od, uint32_t ms) {
    if (x.etap >= P_ILE || x.sek < 5 || x.sek > 600 || x.lekki > 3600 || x.gleboki > 3600) return;
    w_ = x, ms_ = ms, jest_ = !x.przerwany;
    przerwany = x.przerwany != 0;
    strncpy(kto, od, sizeof(kto) - 1);
  }
  void zapomnij() { jest_ = przerwany = false; }
  bool przerwany = false;
  // numer etapu teraz; START = moduł wstaje po śnie, KONIEC = po wszystkim, -1 = nic nie wiadomo
  int etap(uint32_t ms) const {
    if (!jest_) return -1;
    uint32_t t = w_.trwa + (ms - ms_);
    int e = w_.etap;
    while (e < KONIEC) {
      const uint32_t d = (e < P_LEKKI ? w_.sek : e == P_LEKKI ? w_.lekki : e == P_GLEBOKI ? w_.gleboki : 35) * 1000u;
      if (t < d) return e;
      t -= d, e++;
      if ((e == P_KARTA || e == P_BEZ_KARTY) && !w_.karta) e++;
    }
    return KONIEC;
  }
  static const char *nazwa(int e) { return e >= 0 && e < P_ILE ? POBOR_TXT[e] : e == START ? "modul wstaje" : nullptr; }

 private:
  SyncEtap w_;
  uint32_t ms_ = 0;
  bool jest_ = false;
};

struct Proby {  // średnia, rozrzut i skrajne wartości z odczytów
  uint32_t n = 0;
  double suma = 0, kw = 0;
  float mn = 0, mx = 0;
  void dodaj(float x) {
    mn = n ? std::min(mn, x) : x, mx = n ? std::max(mx, x) : x;
    n++, suma += x, kw += (double) x * x;
  }
  void dodaj(const Proby &p) {
    if (!p.n) return;
    mn = n ? std::min(mn, p.mn) : p.mn, mx = n ? std::max(mx, p.mx) : p.mx;
    n += p.n, suma += p.suma, kw += p.kw;
  }
  float sr() const { return n ? (float) (suma / n) : NAN; }
  float rozrzut() const { return n ? (float) std::sqrt(std::max(0.0, kw / n - suma / n * (suma / n))) : 0; }
};

struct MierPunkt {
  float mn = NAN, sr = NAN, mx = NAN;
};
struct MierEtap {
  uint32_t od = 0, sek = 0;  // sekundy od startu testu, czas trwania
  float skad = NAN;          // średnia poprzedniego etapu, do opisu skoku
  double mah = 0;
  Proby p;
  char nazwa[20] = {};       // z badanego modułu albo wpisana; pusta = opis skoku
};

class TestMiernika {
 public:
  static const int PUNKTOW = 240, ETAPOW = 20, POMIN = 5;  // POMIN: sekundy na uspokojenie po nazwanym etapie
  struct Dane {
    MierPunkt p[PUNKTOW];
    MierEtap e[ETAPOW];
  };
  std::unique_ptr<Dane> d;
  bool trwa = false, plan = false;   // plan: start, etapy i koniec podaje badany moduł
  int etapow = 0, licznik = 0;       // licznik: który licznik mierzy
  uint32_t dlugosc = 0, sek = 0, krok = 1, od_ts = 0;
  double mah = 0, wh = 0;
  Proby p;

  bool jest() const { return d != nullptr; }
  bool czeka() const { return plan && trwa && !ruszyl_; }
  bool start(int nr, uint32_t sekund, bool z_planu, uint32_t ts) {
    d.reset(new (std::nothrow) Dane());
    if (!d) return false;
    trwa = true, plan = z_planu, ruszyl_ = !z_planu, licznik = nr, dlugosc = sekund, od_ts = ts;
    etapow = 1, sek = 0, krok = 1, mah = wh = 0, ma_ms_ = false, punkt_ = -1, plan_e_ = -1;
    p = kand_ = kpkt_ = Proby();
    kmah_ = 0;
    return true;
  }
  void stop() {
    if (!trwa) return;
    dolacz_kandydata_();
    trwa = false;
    if (!ruszyl_) d.reset();  // nic się nie zaczęło
  }
  void zamknij() { trwa = false, d.reset(); }

  enum Zdarzenie { NIC, POMIAR, KONIEC };
  // co sekundę; ma, v = NAN, gdy nie było odczytu; etap = PlanEtapow::etap
  Zdarzenie tick(uint32_t ms, uint32_t ts, float ma, float v, int etap_planu) {
    if (!trwa) return NIC;
    if (!ruszyl_) {
      if (etap_planu < 0 || etap_planu >= PlanEtapow::KONIEC) return NIC;
      ruszyl_ = true, od_ts = ts;
    }
    if (!ma_ms_) ma_ms_ = true, start_ = ost_ = ms;
    const float dt = (ms - ost_) / 1000.0f;
    ost_ = ms;
    sek = (ms - start_) / 1000;
    if (plan && etap_planu >= 0 && etap_planu != plan_e_) {
      if (etap_planu >= PlanEtapow::KONIEC) return stop(), KONIEC;
      nowy_etap_(sek, PlanEtapow::nazwa(etap_planu), plan_e_ < 0);
      plan_e_ = etap_planu;
    }
    if (!std::isnan(ma)) {
      const double q = ma * (double) dt / 3600;
      p.dodaj(ma), mah += q;
      if (!std::isnan(v)) wh += q * v / 1000;
      punkt(ma);
      if (plan_e_ >= 0) {
        MierEtap &e = teraz_();
        e.mah += q;
        if (sek - e.od >= (uint32_t) POMIN) e.p.dodaj(ma);
      } else {
        skok_(ma, q);
      }
    }
    teraz_().sek = sek - teraz_().od + 1;
    if (dlugosc && sek + 1 >= dlugosc) return stop(), KONIEC;
    return POMIAR;
  }
  int punktow() const { return punkt_ + 1; }
  void nazwij(int i, const std::string &t) {
    if (!d || i < 0 || i >= etapow) return;
    char (&n)[20] = d->e[i].nazwa;
    memset(n, 0, sizeof(n));
    strncpy(n, t.c_str(), sizeof(n) - 1);
  }
  int etap_w(uint32_t s) const {  // etap trwający w tej sekundzie
    int e = 0;
    for (int i = 1; i < etapow; i++)
      if (d->e[i].od <= s) e = i;
    return e;
  }

 private:
  MierEtap &teraz_() { return d->e[etapow - 1]; }
  void punkt(float ma) {
    while (sek / krok >= (uint32_t) PUNKTOW) {
      for (int i = 0; i < PUNKTOW; i++) d->p[i] = i < PUNKTOW / 2 ? razem_(d->p[2 * i], d->p[2 * i + 1]) : MierPunkt();
      krok *= 2, punkt_ = -1;  // trwający punkt zaczyna się od połączonego
      for (int i = 0; i < PUNKTOW; i++)
        if (!std::isnan(d->p[i].sr)) punkt_ = i;
      kpkt_ = Proby();
      const MierPunkt &x = d->p[std::max(0, punkt_)];
      if (punkt_ >= 0 && sek / krok == (uint32_t) punkt_) {
        const uint32_t n = std::max<uint32_t>(1, krok / 2);
        kpkt_.n = n, kpkt_.suma = (double) x.sr * n, kpkt_.mn = x.mn, kpkt_.mx = x.mx;
      }
    }
    const int i = sek / krok;
    if (i != punkt_) punkt_ = i, kpkt_ = Proby();
    kpkt_.dodaj(ma);
    d->p[i].mn = kpkt_.mn, d->p[i].sr = kpkt_.sr(), d->p[i].mx = kpkt_.mx;
  }
  static MierPunkt razem_(const MierPunkt &a, const MierPunkt &b) {
    if (std::isnan(a.sr)) return b;
    if (std::isnan(b.sr)) return a;
    MierPunkt x;
    x.mn = std::min(a.mn, b.mn), x.sr = (a.sr + b.sr) / 2, x.mx = std::max(a.mx, b.mx);
    return x;
  }
  void nowy_etap_(uint32_t od, const char *nazwa, bool pierwszy) {
    if (!pierwszy) {
      if (etapow >= ETAPOW) return;
      const float s = teraz_().p.sr();
      teraz_().sek = od - teraz_().od;
      etapow++;
      teraz_() = MierEtap();
      teraz_().od = od, teraz_().skad = s;
    }
    if (nazwa) strncpy(teraz_().nazwa, TL(nazwa), sizeof(teraz_().nazwa) - 1);
  }
  // Skok: 3 kolejne odczyty po tej samej stronie, dalej od średniej etapu niż jej zwykły rozrzut (Wi-Fi sam skacze o kilkadziesiąt mA)
  void skok_(float ma, double q) {
    MierEtap &e = teraz_();
    const float sr = e.p.sr();
    const float prog = std::max(std::max(8.0f, 0.15f * std::fabs(sr)), 2.5f * e.p.rozrzut());
    const bool inny = e.p.n >= 5 && std::fabs(ma - sr) > prog && etapow < ETAPOW;
    if (!inny || (kand_.n && (kand_.sr() > sr) != (ma > sr))) dolacz_kandydata_();
    if (!inny) return e.p.dodaj(ma), void(e.mah += q);
    if (!kand_.n) kand_od_ = sek;
    kand_.dodaj(ma), kmah_ += q;
    if (kand_.n < 3) return;
    nowy_etap_(kand_od_, nullptr, false);
    teraz_().p = kand_, teraz_().mah = kmah_;
    kand_ = Proby(), kmah_ = 0;
  }
  void dolacz_kandydata_() {
    if (!d || !kand_.n) return;
    teraz_().p.dodaj(kand_), teraz_().mah += kmah_;
    kand_ = Proby(), kmah_ = 0;
  }

  bool ruszyl_ = false, ma_ms_ = false;
  uint32_t start_ = 0, ost_ = 0, kand_od_ = 0;
  int punkt_ = -1, plan_e_ = -1;
  Proby kand_, kpkt_;
  double kmah_ = 0;
};
inline PlanEtapow plan_etapow;
inline TestMiernika test_mier;

}  // namespace kolaj
