#pragma once
// =====================================================================
//  Nauka baterii (v0.48): moduł z miernikiem prądu sam poznaje swoje ogniwo
//
//  - pojemność: mAh od pełnej do rozładowanej (i z powrotem) podzielone przez zmianę stanu; każdy taki
//    cykl poprawia średnią, głębszy waży więcej
//  - opór ogniwa z przewodami: skoki prądu (ekran, Wi-Fi, ładowarka) i skoki napięcia, które za nimi idą;
//    dzięki temu procent nie skacze przy obciążeniu ani ładowaniu
//  - krzywa napięcia: po pełnym rozładowaniu przebieg tego ogniwa miesza się z książkowym
//  - cykle: podłączenie krótsze niż 3 minuty nie przerywa cyklu, trwający cykl przetrwa restart i sen
//  Tu jest sama logika, bez płytki: test narzedzia/test_ogniwo.cpp. Pomiar i zapis w bateria.h.
// =====================================================================
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>

namespace kolaj {

// układ zapisu jak w v0.33 (52 bajty): dopisane pola zajmują dawne wypełnienie, 0 = nie wiadomo
struct BatCykl {
  uint32_t start, sek;
  float mah, sr_i, min_i, max_i, sr_v, min_v, max_v, sr_w, min_w, max_w;
  uint8_t tryb;             // 1 = ładowanie, 2 = praca z baterii
  uint8_t proc_od, proc_do; // % + 1
  uint8_t rez;
};
static_assert(sizeof(BatCykl) == 52, "zapis cykli");

struct BatCzesc {  // trwający cykl
  uint8_t tryb, proc_od, rez[2];
  uint32_t start;
  float sek, mah, sek_v, suma_v, suma_w;  // sek_v = czas z pomiarem (bez snu)
  float min_i, max_i, min_v, max_v, min_w, max_w;
};

static const int BAT_PROGOW = 12, BAT_TESTOW = 5;
static const float BAT_NAP[BAT_PROGOW] = {3.0f, 3.3f, 3.5f, 3.6f, 3.7f, 3.75f, 3.8f, 3.87f, 3.95f, 4.05f, 4.15f, 4.2f};
static const float BAT_STAN[BAT_PROGOW] = {0, 3, 10, 20, 40, 50, 58, 68, 78, 90, 98, 100};

struct BatNauka {  // zapis w NVS
  uint32_t magic;
  float poj, waga;       // zmierzona pojemność mAh i ile jest warta (0,1 = jeszcze nic nie wiadomo)
  uint16_t pomiarow;
  uint8_t krzywych;      // ile pełnych rozładowań poprawiło krzywą
  uint8_t kotwica;       // liczenie ładunku: 0 = nie, 1 = od pełnej, 2 = od rozładowanej
  uint8_t czysta;        // od pełnej bez ładowania po drodze
  uint8_t rez[3];
  float kot_mah, kot_stan;
  float opor_i, opor_u;  // sumy do oporu
  float krzywa[BAT_PROGOW], progi[BAT_PROGOW];
  float stan_pracy;      // stan wg napięcia pod koniec pracy z baterii, %
  uint32_t ost;          // ostatni pomiar (czas od 1970)
  BatCzesc trwa, nowa;
  float test_ma[BAT_TESTOW];  // test baterii; 0 = nie było
  uint32_t test_czas;
  float lad_ma, lad_v;   // ostatni test ładowarki
  uint32_t lad_czas;
};

class Ogniwo {
 public:
  static const uint32_t MAGIC = 0x4F474E31;  // "OGN1"
  static constexpr float PEWNY_S = 180, NAJKROTSZY_S = 300;
  BatNauka z{};
  std::function<void(const BatCykl &)> cykl;             // skończony cykl
  std::function<void(float, float)> zmierzona;           // nowy pomiar pojemności: pomiar, średnia
  std::function<void(float, float)> ladowarka;           // 35 s po podłączeniu: mA, V

  void od_nowa(float poj) {  // inna bateria; trwający cykl i testy zostają
    z.magic = MAGIC;
    z.poj = poj;
    z.waga = 0.1f;
    z.pomiarow = z.krzywych = z.kotwica = 0;
    z.opor_i = z.opor_u = 0;
    memcpy(z.krzywa, BAT_STAN, sizeof(z.krzywa));
    memset(z.progi, 0, sizeof(z.progi));
    z.stan_pracy = 100;
  }
  void wczytany(float poj) {
    bool ok = z.magic == MAGIC && z.poj >= 50 && z.poj <= 30000 && z.waga > 0 && z.trwa.tryb < 3 && z.nowa.tryb < 3;
    for (float x : z.krzywa) ok = ok && x >= 0 && x <= 100;
    if (!ok) {
      z = {};
      od_nowa(poj);
    }
  }
  bool poznana() const { return z.pomiarow > 0; }
  // opór jednego ogniwa z przewodami, omy; na początek przyjęte 0,1
  float opor() const { return std::min(0.6f, std::max(0.02f, (0.1f * 0.05f + z.opor_u) / (0.05f + z.opor_i))); }
  bool opor_znany() const { return z.opor_i > 0.2f; }
  // stan w % z napięcia ogniwa bez obciążenia
  float stan(float v) const {
    if (v <= BAT_NAP[0]) return 0;
    for (int k = 1; k < BAT_PROGOW; k++)
      if (v <= BAT_NAP[k]) return z.krzywa[k - 1] + (v - BAT_NAP[k - 1]) / (BAT_NAP[k] - BAT_NAP[k - 1]) * (z.krzywa[k] - z.krzywa[k - 1]);
    return 100;
  }
  // napięcie, jakie ogniwo miałoby bez obciążenia i bez ładowania, uśrednione z ok. minuty
  float spoczynkowe() const { return ocv_; }
  float ladowane_s() const { return z.nowa.tryb == 1 ? z.nowa.sek : z.trwa.tryb == 1 ? z.trwa.sek : 0; }
  int tryb() const { return z.trwa.tryb; }
  const BatCzesc &trwa() const { return z.trwa; }

  // minuty do pełnej: do 80 % pełnym prądem, potem ładowarka go zmniejsza
  static int do_pelnej(float poj, float proc, float ma) {
    if (std::isnan(proc) || std::isnan(ma) || ma < 15) return -1;
    const float a = std::max(0.0f, 80 - proc), b = 100 - std::max(80.0f, proc);
    const float m = poj / 100 * (a + b / 0.6f) / ma * 60;
    return m > 30000 ? -1 : (int) lroundf(m);
  }

  // pierwsza znana godzina po starcie. sen_s > 0: moduł tyle spał i brał sen_ma; działa_s = ile już pracuje
  void po_starcie(uint32_t teraz, float dziala_s, float sen_s, float sen_ma) {
    const float przerwa = z.ost && teraz > z.ost ? teraz - z.ost - dziala_s : 0;
    if (sen_s > 0 && z.trwa.tryb == 2) {
      const float mah = std::max(0.0f, sen_ma) * sen_s / 3600;
      z.trwa.sek += sen_s;
      z.trwa.mah += mah;
      if (z.kotwica) z.kot_mah += z.kotwica == 1 ? mah : -mah;
    } else if (przerwa > 300) {  // był wyłączony: nie wiadomo, co się działo
      zamknij_(z.trwa, proc_);
      z.trwa = z.nowa;
      z.nowa = {};
      z.trwa.start = 0;
      z.kotwica = 0;
    }
    z.ost = teraz;
  }
  // przed snem i wyłączeniem: krótki początek pracy z baterii już się liczy
  void przed_snem() {
    if (z.nowa.tryb == 2 && z.nowa.sek >= 60) przejdz_();
  }

  // co sekundę: teraz = czas albo 0, dt w sekundach, v = całej baterii, i i sr_i w mA (dodatni = z baterii),
  // pelna = ładowarka skończyła
  void krok(uint32_t teraz, float dt, float v, int ogniw, float i, float sr_i, float proc, bool pelna) {
    if (ogniw < 1 || std::isnan(v) || std::isnan(i) || std::isnan(sr_i) || dt <= 0) return;
    if (dt > 10) dt = 1, ost_i_ = NAN;
    proc_ = proc;
    const float o = v / ogniw, a = i / 1000;
    if (!std::isnan(ost_i_)) {
      const float di = a - ost_i_, du = ost_v_ - o;
      if (fabsf(di) > 0.06f && du / di > 0.01f && du / di < 0.8f) {
        z.opor_i += di * di;
        z.opor_u += du * di;
        if (z.opor_i > 5) z.opor_i *= 0.8f, z.opor_u *= 0.8f;  // starsze powoli tracą znaczenie
      }
    }
    ost_i_ = a;
    ost_v_ = o;
    const float bez = o + a * opor();
    ocv_ = std::isnan(ocv_) ? bez : ocv_ + (bez - ocv_) * std::min(1.0f, dt / 60);

    const uint8_t t = sr_i < -15 ? 1 : sr_i > 15 ? 2 : 0;
    if (z.kotwica) z.kot_mah += (z.kotwica == 1 ? i : -i) * dt / 3600;
    if (t == z.trwa.tryb) {
      z.nowa = {};
      dodaj_(z.trwa, teraz, dt, v, i, proc);
    } else {
      if (z.nowa.tryb != t || z.nowa.sek <= 0) z.nowa = {}, z.nowa.tryb = t;
      const float byl = z.nowa.sek;
      dodaj_(z.nowa, teraz, dt, v, i, proc);
      if (t == 1 && z.trwa.tryb == 2) proba_ladowarki_(byl, teraz, v);
      if (z.nowa.sek >= PEWNY_S) przejdz_();
    }
    if (t == 2 && z.trwa.tryb == 2 && z.trwa.sek > 600) {
      z.stan_pracy = stan(ocv_);
      if (z.kotwica == 1 && z.czysta)
        for (int k = 3; k < BAT_PROGOW - 1; k++)
          if (z.progi[k] <= 0 && ocv_ < BAT_NAP[k]) z.progi[k] = std::max(0.1f, z.kot_mah);
    }
    if (pelna && t != 2) {
      if (z.kotwica == 2) pomiar_(z.kot_mah * 0.98f, z.kot_stan);
      z.kotwica = 1;
      z.czysta = 1;
      z.kot_mah = 0;
      memset(z.progi, 0, sizeof(z.progi));
    }
    if (teraz) z.ost = teraz;
  }

 private:
  static void dodaj_(BatCzesc &c, uint32_t teraz, float dt, float v, float i, float proc) {
    const float ai = fabsf(i), w = v * ai / 1000;
    if (c.sek_v <= 0) {
      c.min_i = c.max_i = ai;
      c.min_v = c.max_v = v;
      c.min_w = c.max_w = w;
    }
    c.min_i = std::min(c.min_i, ai), c.max_i = std::max(c.max_i, ai);
    c.min_v = std::min(c.min_v, v), c.max_v = std::max(c.max_v, v);
    c.min_w = std::min(c.min_w, w), c.max_w = std::max(c.max_w, w);
    c.sek += dt;
    c.sek_v += dt;
    c.mah += ai * dt / 3600;
    c.suma_v += v * dt;
    c.suma_w += w * dt;
    if (!c.proc_od && !std::isnan(proc)) c.proc_od = procent_(proc);
    if (!c.start && teraz) c.start = teraz - (uint32_t) c.sek;
  }
  static uint8_t procent_(float p) { return std::isnan(p) ? 0 : (uint8_t) lroundf(std::min(100.0f, std::max(0.0f, p))) + 1; }
  // 15 s na ustalenie prądu, potem 20 s średniej
  void proba_ladowarki_(float byl, uint32_t teraz, float v) {
    const BatCzesc &n = z.nowa;
    if (byl < 15 && n.sek >= 15) lad_sek_ = n.sek, lad_mah_ = n.mah, lad_v_ = n.suma_v;
    if (byl >= 35 || n.sek < 35 || lad_sek_ < 15 || n.sek - lad_sek_ < 10) return;
    const float s = n.sek - lad_sek_;
    z.lad_ma = (n.mah - lad_mah_) * 3600 / s;
    z.lad_v = (n.suma_v - lad_v_) / s;
    z.lad_czas = teraz;
    lad_sek_ = 0;
    if (ladowarka) ladowarka(z.lad_ma, z.lad_v);
  }
  void zamknij_(const BatCzesc &c, float proc) {
    if (!c.tryb || !c.start || c.sek < NAJKROTSZY_S || c.sek_v <= 0 || c.mah < z.poj * 0.01f) return;
    BatCykl k{};
    k.start = c.start;
    k.sek = (uint32_t) c.sek;
    k.mah = c.mah;
    k.tryb = c.tryb;
    k.sr_i = c.mah * 3600 / c.sek;
    k.min_i = c.min_i, k.max_i = c.max_i;
    k.sr_v = c.suma_v / c.sek_v, k.min_v = c.min_v, k.max_v = c.max_v;
    k.sr_w = c.suma_w / c.sek_v, k.min_w = c.min_w, k.max_w = c.max_w;
    k.proc_od = c.proc_od;
    k.proc_do = procent_(proc);
    if (cykl) cykl(k);
  }
  void przejdz_() {  // nowy stan trwa dość długo: stary cykl skończył się, gdy ten się zaczął
    zamknij_(z.trwa, z.nowa.proc_od ? z.nowa.proc_od - 1 : NAN);
    if (z.trwa.tryb == 2 && z.trwa.sek > 600 && z.stan_pracy <= 45) {
      const float wlad = z.nowa.tryb == 1 ? z.nowa.mah : 0;
      if (z.kotwica == 1) pomiar_(z.kot_mah + wlad, z.stan_pracy);
      z.kotwica = 2;
      z.kot_stan = z.stan_pracy;
      z.kot_mah = wlad;
    }
    if (z.nowa.tryb == 1) z.czysta = 0;
    z.trwa = z.nowa;
    z.nowa = {};
  }
  // mah = tyle przeszło między pełną baterią a stanem s (%)
  void pomiar_(float mah, float s) {
    const float czesc = 1 - s / 100, p = mah / czesc;
    if (czesc < 0.55f || p < 100 || p > 20000 || (p < z.poj * 0.15f) || p > z.poj * 6) return;
    // przebieg napięcia tego ogniwa: końce zostają książkowe, środek do połowy zmierzony
    if (z.kotwica == 1 && z.czysta && s <= 10) {
      float n[BAT_PROGOW];
      memcpy(n, z.krzywa, sizeof(n));
      for (int k = 3; k < BAT_PROGOW - 1; k++) {
        if (z.progi[k] <= 0) continue;
        const float x = std::min(BAT_STAN[k] + 20, std::max(BAT_STAN[k] - 20, 100 - z.progi[k] / p * 100));
        n[k] += (x - n[k]) * (z.krzywych ? 0.3f : 0.5f);
      }
      for (int k = 3; k < BAT_PROGOW - 1; k++) n[k] = std::min(99.0f, std::max(n[k], n[k - 1] + 0.5f));
      memcpy(z.krzywa, n, sizeof(n));
      if (z.krzywych < 255) z.krzywych++;
    }
    const float w = czesc * czesc * czesc;
    z.poj += (p - z.poj) * w / (z.waga + w);
    z.waga = std::min(2.0f, z.waga + w);
    if (z.pomiarow < 65535) z.pomiarow++;
    if (zmierzona) zmierzona(p, z.poj);
  }
  float ost_i_ = NAN, ost_v_ = NAN, ocv_ = NAN, proc_ = NAN;
  float lad_sek_ = 0, lad_mah_ = 0, lad_v_ = 0;
};

// Test baterii: pobór prądu w pięciu stanach modułu, po 11 sekund. Wykonanie (ekran, Wi-Fi) w kociol.yaml.
static const char *const BAT_TEST_TXT[BAT_TESTOW] = {"ekran jasny", "ekran przygaszony", "ekran zgaszony", "oszczedne Wi-Fi", "bez Wi-Fi"};
class TestBaterii {
 public:
  static const uint32_t ETAP = 11000, USTALA = 4000;
  enum Koniec { TRWA, GOTOWY, DOTYK, LADOWARKA };
  float ma[BAT_TESTOW] = {};
  int etap = -1;
  void start(uint32_t ms) {
    od_ = start_ = ms;
    etap = 0;
    suma_ = 0;
    ile_ = 0;
  }
  bool trwa() const { return etap >= 0; }
  int zostalo_s(uint32_t ms) const { return trwa() ? (int) ((BAT_TESTOW - etap) * ETAP - (ms - od_) + 999) / 1000 : 0; }
  // co sekundę; bezczynny = ms od ostatniego dotknięcia
  Koniec tick(uint32_t ms, uint32_t bezczynny, float i) {
    if (!trwa()) return TRWA;
    if (ms - start_ > 3000 && bezczynny + 1500 < ms - start_) return etap = -1, DOTYK;
    if (std::isnan(i) || i < 5) return etap = -1, LADOWARKA;
    if (ms - od_ >= USTALA) suma_ += i, ile_++;
    if (ms - od_ < ETAP) return TRWA;
    ma[etap] = ile_ ? suma_ / ile_ : 0;
    suma_ = 0;
    ile_ = 0;
    od_ = ms;
    if (++etap < BAT_TESTOW) return TRWA;
    etap = -1;
    return GOTOWY;
  }

 private:
  uint32_t od_ = 0, start_ = 0;
  float suma_ = 0;
  int ile_ = 0;
};

}  // namespace kolaj
