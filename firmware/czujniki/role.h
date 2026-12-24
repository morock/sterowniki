#pragma once
// Tryby pracy KC868-A16: Rekuperator, Kociol, Akwarium, Czujniki.
// Kocioł i akwarium liczą te same pliki co w modułach z ekranem (firmware/moduly: kociol.h, akwarium.h,
// synchro.h), więc ekrany w domu widzą tę płytkę tak samo jak moduł kotła albo akwarium.
// Rekuperator zostaje w rek_siec.h. Zmiana trybu działa po restarcie.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
#include "esphome/core/preferences.h"
#include "kociol.h"
#include "akwarium.h"
#include "synchro.h"
#include "wejscia.h"
#include "lcd_menu.h"

namespace role {

using lcd::dwa;
using lcd::tekst;

enum Tryb : uint8_t { REKUPERATOR, KOCIOL, AKWARIUM, CZUJNIKI, TRYBOW };
static const char *const TRYB_TXT[TRYBOW] = {"Rekuperator", "Kociol", "Akwarium", "Czujniki"};

struct Ust {
  uint32_t magic;
  uint8_t tryb;
  uint8_t we[kolaj::ROL];   // wejście podajnika, pompy, zasilania: 0-15, 19 = brak
  uint8_t ds_woda, ds_powrot;  // 0 = brak, 1-4 = DS
  uint8_t rez[2];
  float g_imp, zasobnik, tona_zl;
};
static const uint32_t MAGIC = 0x524F4C31;  // "ROL1"

inline std::string st(float v) { return std::isnan(v) ? std::string("--") : tekst("%.1f", v); }
inline std::string kg(float v) { return std::isnan(v) ? std::string("--") : v < 100 ? tekst("%.1f kg", v) : tekst("%.0f kg", v); }

class Role {
 public:
  Ust u{};
  uint8_t tryb = REKUPERATOR;     // działający od startu; u.tryb może już być następny
  bool w_sieci = false;           // "widoczny dla modułów z ekranem"

  bool wlasny() const { return tryb != REKUPERATOR; }

  void wczytaj() {
    pref_ = esphome::global_preferences->make_preference<Ust>(0x524F4C45u);
    if (!pref_.load(&u) || u.magic != MAGIC || u.tryb >= TRYBOW) {
      u = {};
      u.magic = MAGIC;
      u.we[kolaj::R_PODAJNIK] = 1;  // wejście 2, jak w dawnym programie tej płytki
      u.we[kolaj::R_POMPA] = u.we[kolaj::R_ZASILANIE] = kolaj::WEJ_BRAK;
      u.g_imp = 21;
      u.zasobnik = 600;
      u.tona_zl = 0;
    }
    tryb = u.tryb;
  }
  void zapisz() {
    pref_.save(&u);
    esphome::global_preferences->sync();
    zastosuj_();
  }

  void start(const std::string &nazwa, const std::string &wysw, const std::string &program, const std::string &klucz) {
    if (!wlasny()) return;
    using namespace kolaj;
    pogoda::historia.init();
    koc.log = [](Kat k, const std::string &t) { pogoda::loguj(k, t, koc.czas_ok ? koc.teraz : 0); };
    pompa.log = akw.log = koc.log;
    akw.init();
    const char *const N[4] = {"Akwarium", "DS2", "DS3", "DS4"};
    if (tryb == AKWARIUM) akw.wczytaj(N);
    zastosuj_();

    sync_modul.nazwa = nazwa;
    sync_modul.program = program;
    sync_modul.klucz = klucz;
    wysw_ = wysw;
    sync_modul.opisz = [this](SyncObecny &o) {
      bool al = false;
      wpisz_(o.opis, sizeof(o.opis), skrot(al));
      o.alarm = al;
    };
    sync_modul.przedstaw = [this](SyncNazwa &x) {
      wpisz_(x.nazwa, sizeof(x.nazwa), wysw_);
      wpisz_(x.opis, sizeof(x.opis), "KC868-A16");
    };
    sync_modul.moj_ekran = [this](SyncEkran &x) {
      wpisz_(x.co, sizeof(x.co), TRYB_TXT[tryb]);
      for (int i = 0; i < pogoda::CZUJNIKI; i++) x.czujnikow += !std::isnan(t_[i]);
    };
    sync_modul.moje_czujniki = [this](SyncCzujniki &x) { czujniki_(x); };
    sync_modul.wykonaj = [this](const char *kto, int co, float v, uint32_t ts) { return polecenie_(kto, co, v, ts); };
    sync_modul.start(tryb == KOCIOL ? M_KOCIOL : tryb == AKWARIUM ? M_AKWARIUM : M_ODBIOR);
    sync_modul.chce_kociol = false;
    if (tryb == KOCIOL) {
      koc.init();
      pompa.init();
      wejscia.start_z_petli();
    }
    gotowe_ = true;
  }

  // co ok. 20 ms: 16 wejść (bit 1 = wyłączone)
  void probka(bool ok, uint16_t stan, uint32_t ms) {
    if (gotowe_ && tryb == KOCIOL) kolaj::wejscia.petla(ok, stan, 0x22, ms);
  }
  // co 200 ms
  void petla() {
    if (gotowe_ && w_sieci) kolaj::sync_modul.petla();
  }
  // co sekundę; t, h: DHT1, DHT2, DS1-DS4
  void tick(const float *t, const float *h, time_t ts, bool ok) {
    if (!gotowe_) return;
    using namespace kolaj;
    for (int i = 0; i < pogoda::CZUJNIKI; i++) t_[i] = t[i], h_[i] = h[i];
    koc.teraz = ts;
    koc.czas_ok = ok;
    if (ok && licznik_++ % 60 == 5)
      for (int i = 0; i < pogoda::CZUJNIKI; i++) {
        pogoda::historia.dodaj(i, t[i], h[i], ts);
        pogoda::trendy.dodaj(i, t[i], h[i]);
      }
    if (tryb == AKWARIUM) {
      const bool pierwszy = !std::isnan(t[0]);
      akw.d.pow_t = pierwszy ? t[0] : t[1];
      akw.d.pow_h = pierwszy ? h[0] : h[1];
      akw.tick(t + pogoda::DS_PIERWSZY, ts, ok);
    }
    if (tryb == KOCIOL) kociol_(ts, ok);
  }
  void wylaczenie() {  // przed restartem i aktualizacją
    if (!gotowe_) return;
    pogoda::historia.zapisz();
    if (tryb == KOCIOL) {
      kolaj::koc.zapisz(true);
      kolaj::pompa.zapisz(true);
    }
  }

  // opis dla innych modułów i Home Assistanta
  std::string skrot(bool &alarm) const {
    using namespace kolaj;
    alarm = false;
    if (tryb == AKWARIUM) {
      alarm = akw.alarm();
      return akw.skrot();
    }
    if (tryb == KOCIOL) {
      const std::string o = alarm_kotla_();
      alarm = !o.empty();
      if (alarm) return o;
      static const char *const T[4] = {"", "pali, ", "podtrzymuje, ", "stoi, "};
      return std::string(T[koc.tryb()]) + "woda " + st(koc.woda) + "°, wegiel " + koc_kg(koc.s->zasobnik_kg);
    }
    std::string x;
    for (float v : t_)
      if (!std::isnan(v)) x += (x.empty() ? "" : "  ") + st(v) + "°";
    return x.empty() ? std::string("brak czujnikow") : x;
  }

  // ---- LCD ----
  std::vector<std::string> glowna(const std::string &godz, const std::string &wersja) const {
    using namespace kolaj;
    bool al = false;
    std::string s = skrot(al);
    const bool miga = al && esphome::millis() / 3000 % 2;  // na zmianę: ostrzeżenie i zwykły wiersz
    s.erase(std::remove_if(s.begin(), s.end(), [](char c) { return (uint8_t) c >= 0x80; }), s.end());
    if (tryb == KOCIOL) {
      static const char *const T[4] = {"Kociol", "Kociol pali", "Podtrzymuje", "Kociol stoi"};
      const float dni = koc.dni_do_konca();
      return {miga ? "! " + s : lcd::gora(koc.aktywny ? "Podaje wegiel" : T[koc.tryb()], wersja, godz, esphome::millis()),
              dwa("Wegiel " + kg(koc.s->zasobnik_kg), std::isnan(dni) ? std::string("-- d") : tekst("%.0f d", dni), lcd::SZER),
              dwa("Dzis " + kg(koc.dzis_kg()), tekst("%ux", (unsigned) koc.dzis_imp()), lcd::SZER),
              dwa("Woda " + st(koc.woda), "powr " + st(kolaj::sync_modul.b.powrot), lcd::SZER)};
    }
    std::vector<std::string> w = {miga ? "! " + s : lcd::gora(tryb == AKWARIUM ? (al ? "Akwarium !" : "Akwarium OK") : "Czujniki", wersja, godz, esphome::millis())};
    if (tryb == AKWARIUM) {
      for (const auto &c : akw.d.c)
        if (c.jest && w.size() < 4) w.push_back(dwa(c.nazwa, st(c.t) + " C", lcd::SZER));
      if (w.size() < 4) w.push_back(dwa("Powietrze", st(akw.d.pow_t) + " C", lcd::SZER));
    } else {
      w.push_back("DHT " + st(t_[0]) + "  " + st(t_[1]));
      w.push_back("DS  " + st(t_[2]) + "  " + st(t_[3]));
      w.push_back("DS  " + st(t_[4]) + "  " + st(t_[5]));
    }
    return w;
  }
  std::vector<std::string> szczegoly() const {
    using namespace kolaj;
    if (tryb == AKWARIUM) {
      std::vector<std::string> w;
      for (const auto &c : akw.d.c) {
        if (!c.jest) continue;
        w.push_back(dwa(c.nazwa, st(c.t) + " C"));
        w.push_back(" dzis " + st(c.tmin) + " do " + st(c.tmax));
        w.push_back(std::string(" na godzine ") + (std::isnan(c.trend) ? std::string("--") : tekst("%+.1f", c.trend)));
      }
      w.push_back(dwa("Zakres", st(akw.u.min) + "-" + st(akw.u.max)));
      return w;
    }
    const uint32_t od = koc.od_podania();
    const float zl = koc.zl(koc.dzis_kg());
    std::vector<std::string> w = {
        dwa("Podajnik", koc.aktywny ? "pracuje" : "stoi"),
        dwa("Ostatnio", od ? tekst("%uh %02um temu", (unsigned) (od / 3600), (unsigned) (od / 60 % 60)) : std::string("--")),
        dwa("Praca dzis", tekst("%u min", (unsigned) (koc.dzis_sek() / 60))),
        dwa("W tym noc", kg(koc.dzis_noc())),
        dwa("Wczoraj", kg(koc.wczoraj_kg())),
        dwa("Srednio", kg(koc.srednia())),
        dwa("Miesiac", kg(koc.miesiac_kg())),
        dwa("Razem", kg(koc.s->licz[2].kg)),
        dwa("Popiol", kg(koc.popiol_kg()))};
    if (!std::isnan(zl)) w.push_back(dwa("Koszt dzis", tekst("%.2f zl", zl)));
    if (u.we[R_POMPA] < 16)
      w.push_back(dwa("Pompa dzis", tekst("%uh %02um", (unsigned) (pompa.s.sek_dzis / 3600), (unsigned) (pompa.s.sek_dzis / 60 % 60))));
    if (u.we[R_ZASILANIE] < 16) w.push_back(dwa("Zasilanie", wejscia.praca[R_ZASILANIE] ? "jest" : "BRAK"));
    return w;
  }
  static std::vector<std::string> zdarzenia() {
    std::vector<std::string> w;
    for (const auto &x : pogoda::wpisy) {
      if (x.t.empty()) break;
      std::string s = x.ts ? kolaj::koc_data(x.ts) : std::string("po starcie");
      w.push_back(s);
      std::string t = x.t;
      t.erase(std::remove_if(t.begin(), t.end(), [](char c) { return (uint8_t) c >= 0x80; }), t.end());
      for (size_t i = 0; i < t.size() && i < 54; i += 18) w.push_back(" " + t.substr(i, 18));
    }
    if (w.empty()) w.push_back("brak");
    return w;
  }

  // środek na stronie głównej kotła
  static const int ZASYPOW = 24, CZYNNOSCI = ZASYPOW + 2;
  static std::string czynnosc_txt(int i) {
    return i == 0 ? "nic" : i <= ZASYPOW ? tekst("zasyp %d kg", i * 25) : std::string("popiol wynies.");
  }
  static void czynnosc(int i) {
    if (i > 0 && i <= ZASYPOW) kolaj::koc.zaladuj(i * 25);
    if (i == ZASYPOW + 1) kolaj::koc.popiol_oprozniony();
  }

  static std::string we_txt(uint8_t w) { return w < 16 ? "We " + std::to_string(w + 1) : std::string("brak"); }
  static uint8_t we_nast(uint8_t w, int d) {  // brak, 1..16
    const int i = ((w < 16 ? w + 1 : 0) + d + 17) % 17;
    return i ? i - 1 : kolaj::WEJ_BRAK;
  }
  void opcje(std::vector<lcd::Opcja> &codzienne, std::vector<lcd::Opcja> &o) {  // o = menu serwisowe
    if (tryb == KOCIOL) {
      static const char *const N[kolaj::ROL] = {"Podajnik", "Pompa CO", "Zasilanie"};
      for (int r = 0; r < kolaj::ROL; r++)
        o.push_back({N[r], [this, r] { return we_txt(u.we[r]); }, [this, r](int d) { u.we[r] = we_nast(u.we[r], d); zapisz(); }, {}, {}});
      o.push_back({"Gramy / impuls", [this] { return tekst("%.1f", u.g_imp); }, [this](int d) { u.g_imp = zakres_(u.g_imp + d * 0.5f, 0.5f, 500); zapisz(); }, {}, {}});
      o.push_back({"Zasobnik", [this] { return kg(u.zasobnik); }, [this](int d) { u.zasobnik = zakres_(u.zasobnik + d * 10, 10, 2000); zapisz(); }, {}, {}});
      codzienne.push_back({"Stan wegla", [] { return kg(kolaj::koc.s->zasobnik_kg); }, [](int d) { kolaj::koc.ustaw_stan(zakres_(kolaj::koc.s->zasobnik_kg + d * 5, 0, 2000)); }, {}, {}});
      codzienne.push_back({"Cena tony", [this] { return u.tona_zl > 0 ? tekst("%.0f zl", u.tona_zl) : std::string("brak"); }, [this](int d) { u.tona_zl = zakres_((u.tona_zl > 0 ? u.tona_zl : 1000) + d * 50, 0, 5000); zapisz(); }, {}, {}});
      o.push_back({"Woda z", [this] { return ds_txt_(u.ds_woda); }, [this](int d) { u.ds_woda = (u.ds_woda + d + 5) % 5; zapisz(); }, {}, {}});
      o.push_back({"Powrot z", [this] { return ds_txt_(u.ds_powrot); }, [this](int d) { u.ds_powrot = (u.ds_powrot + d + 5) % 5; zapisz(); }, {}, {}});
    }
    if (tryb == AKWARIUM) {
      using kolaj::akw;
      for (int i = 0; i < 4; i++)
        o.push_back({"DS" + std::to_string(i + 1), [i] { return std::string(kolaj::AKW_NAZWY[akw.u.nazwa[i]]); },
                     [i](int d) { akw.u.nazwa[i] = (akw.u.nazwa[i] + d + kolaj::AKW_NAZW) % kolaj::AKW_NAZW; akw.zmien(); }, {}, {}});
      codzienne.push_back({"Minimum", [] { return st(akw.u.min) + " C"; }, [](int d) { akw.u.min = zakres_(akw.u.min + d * 0.5f, 5, akw.u.max - 0.5f); akw.zmien(); }, {}, {}});
      codzienne.push_back({"Maksimum", [] { return st(akw.u.max) + " C"; }, [](int d) { akw.u.max = zakres_(akw.u.max + d * 0.5f, akw.u.min + 0.5f, 40); akw.zmien(); }, {}, {}});
    }
  }

 private:
  static float zakres_(float v, float a, float b) { return std::min(b, std::max(a, v)); }
  static std::string ds_txt_(uint8_t d) { return d ? "DS" + std::to_string(d) : std::string("brak"); }
  static void wpisz_(char *cel, size_t n, const std::string &s) {
    size_t d = std::min(s.size(), n - 1);
    if (d < s.size())
      while (d && ((uint8_t) s[d] & 0xC0) == 0x80) d--;  // nie urywać w połowie znaku stopnia
    memcpy(cel, s.data(), d);
    cel[d] = 0;
  }
  void zastosuj_() {
    using namespace kolaj;
    for (int r = 0; r < ROL; r++) wejscia.wejscie[r] = u.we[r];
    koc.ust.metoda = 1;
    koc.ust.g_imp = u.g_imp;
    koc.ust.zasobnik_poj = u.zasobnik;
    koc.ust.worek_zl = u.tona_zl;
    koc.ust.worek_kg = 1000;
    koc.ust.ds_woda = (int) u.ds_woda - 1;
    koc.ust.ds_powrot = (int) u.ds_powrot - 1;
  }
  static std::string alarm_kotla_() {
    using namespace kolaj;
    if (zanik_()) return "Brak zasilania pieca";
    if (koc.zgasl) return "PIEC CHYBA ZGASL, woda " + st(koc.woda);
    if (koc.nie_rusza) return "Podajnik nie rusza";
    if (koc.malo_wegla()) return "Malo wegla: " + koc_kg(koc.s->zasobnik_kg);
    if (wejscia.potrzebny() && !wejscia.adres && esphome::millis() > 10000) return "Wejscia nie odpowiadaja";
    return "";
  }
  static bool zanik_() {
    using namespace kolaj;
    return esphome::millis() > 10000 && wejscia.stan(R_ZASILANIE) >= 0 && !wejscia.praca[R_ZASILANIE];
  }
  void kociol_(time_t ts, bool ok) {
    using namespace kolaj;
    Zdarzenie z;
    while (wejscia.odbierz(z)) {
      ESP_LOGI("wejscia", "%s: %s (%u ms)", z.rola == R_PODAJNIK ? "Podajnik" : z.rola == R_POMPA ? "Pompa CO" : "Zasilanie", z.praca ? "start" : "stop", (unsigned) z.ms);
      if (z.rola == R_PODAJNIK) koc.zdarzenie(z.praca, z.licz, z.ms);
      if (z.rola == R_POMPA) pompa.zdarzenie(z.praca, z.licz);
    }
    auto ds = [this](int nr) { return nr < 0 ? NAN : t_[pogoda::DS_PIERWSZY + nr]; };
    koc.woda = ds(koc.ust.ds_woda);
    koc.woda_trend = koc.ust.ds_woda < 0 ? NAN : pogoda::trendy.zmiana(pogoda::DS_PIERWSZY + koc.ust.ds_woda, false);
    auto &b = sync_modul.b;
    b.woda = koc.woda;
    b.powrot = ds(koc.ust.ds_powrot);
    b.dht = t_[0];
    b.wilg = h_[0];
    koc.tick(ts, ok, esphome::millis());
    pompa.tick(ts, ok);
    if (pompa.aktywny) koc.pompa_sekunda();
    const bool brak = zanik_();
    if (brak != zanik_bylo_) koc.log(brak ? K_ALARM : K_OK, brak ? "Brak zasilania pieca" : "Zasilanie pieca wrocilo");
    zanik_bylo_ = brak;
  }
  // polecenia z modułów z ekranem (podpisane kluczem, synchro.h)
  bool polecenie_(const char *kto, int co, float v, uint32_t ts) {
    using namespace kolaj;
    if (tryb != KOCIOL || co < P_ZASYP || co > P_USUN_ZASYP) return false;
    if ((co == P_ZASYP || co == P_POPIOL) && !(v > 0 && v <= 1000)) return false;
    if (co == P_USTAW_STAN && !(v >= 0 && v <= 2000)) return false;
    int nr = -1;
    if (co == P_USUN_ZASYP) {
      for (int i = 0; i < KOC_ZAL; i++)
        if (ts && koc.s->zal[i].ts == ts && koc.s->zal[i].kg > 0) nr = i;
      if (nr < 0) return false;
    }
    koc.log(K_INFO, std::string("Polecenie z ") + kto);
    switch (co) {
      case P_ZASYP: koc.zaladuj(v); break;
      case P_USTAW_STAN: koc.ustaw_stan(v); break;
      case P_PUSTY: {
        const float g = koc.zasobnik_pusty();
        if (!std::isnan(g)) u.g_imp = zakres_(g, 0.5f, 500), zapisz();
        break;
      }
      case P_POPIOL: koc.popiol_zwazony(v); break;
      case P_POPIOL_PUSTY: koc.popiol_oprozniony(); break;
      case P_USUN_ZASYP: koc.usun_zaladunek(nr); break;
    }
    return true;
  }
  void czujniki_(kolaj::SyncCzujniki &x) const {
    using namespace kolaj;
    auto k = [](float v) { return std::isnan(v) ? SYNC_BRAK : (int16_t) lroundf(v * 10); };
    static const char *const N[pogoda::CZUJNIKI] = {"DHT1", "DHT2", "DS1", "DS2", "DS3", "DS4"};
    x.glowny = -1;
    for (int i = 0; i < pogoda::CZUJNIKI; i++) {
      auto &c = x.c[i];
      wpisz_(c.n, sizeof(c.n), N[i]);
      const bool jest = !std::isnan(t_[i]);
      if (jest && x.glowny < 0) x.glowny = i;
      c.t = k(t_[i]);
      c.h = k(h_[i]);
      const auto d = jest && koc.czas_ok ? pogoda::historia.dzis(i, koc.teraz) : pogoda::Wynik{};
      c.tmin = d.t_ok ? k(d.tmin) : SYNC_BRAK;
      c.tmax = d.t_ok ? k(d.tmax) : SYNC_BRAK;
    }
    for (auto &g : x.hist) g = SYNC_BRAK;
    if (x.glowny < 0 || !koc.czas_ok) return;
    x.ost = godzina_lokalna(koc.teraz);
    const uint32_t ge = koc.teraz / 3600;
    for (int i = 0; i < 24; i++) {
      const auto w = pogoda::historia.zapytaj(x.glowny, ge - 23 + i, ge - 22 + i);
      if (w.t_ok) x.hist[i] = k(w.tavg);
    }
  }

  esphome::ESPPreferenceObject pref_;
  std::string wysw_;
  float t_[pogoda::CZUJNIKI] = {NAN, NAN, NAN, NAN, NAN, NAN}, h_[pogoda::CZUJNIKI] = {NAN, NAN, NAN, NAN, NAN, NAN};
  uint32_t licznik_ = 0;
  bool gotowe_ = false, zanik_bylo_ = false;
};
inline Role role;

}  // namespace role
