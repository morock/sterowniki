#pragma once
// =====================================================================
//  Uniwersalny licznik (v0.84): paliwo, węgiel, woda, gaz, prąd, odległość, sztuki
//
//  Trzy niezależne wybory: skąd sygnał, jak liczyć, jaka jednostka. Profil tylko wypełnia je z góry.
//  Ten plik to sama logika (test: narzedzia/test_licznik.cpp). Piny i ekspander: licznik_we.h, ekrany: licznik_ekran.h.
//
//  Jednostki bazowe: ml, g, l, m, Wh, sztuki, sekundy. Przelicznik "przel":
//    impulsy            - ilość na jeden impuls,
//    czas, wtrysk, praca - ilość na sekundę (przy wtrysku: jeden wtryskiwacz stale otwarty).
//  Wszystkie sposoby są proporcjonalne do "przel", dlatego kalibracja to zawsze przel * prawdziwa / policzona.
// =====================================================================
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace kolaj {

enum LicProfil : uint8_t { LP_WYL, LP_WEBASTO, LP_POJAZD, LP_GENERATOR, LP_KOCIOL, LP_PALNIK, LP_WODA, LP_GAZ, LP_PRAD, LP_DROGA, LP_RECZNY, LP_WLASNY, LP_MIERNIK, LP_ILE };
enum LicZrodlo : uint8_t { LZ_IO35, LZ_IO27, LZ_IO22, LZ_EKSP, LZ_KLAWISZ, LZ_INA1, LZ_INA2, LZ_INA3, LZ_ILE };
enum LicSposob : uint8_t { LS_IMPULSY, LS_CZAS, LS_WTRYSK, LS_PRACA, LS_INA, LS_ILE };
enum LicJedn : uint8_t { LJ_LITRY, LJ_MASA, LJ_M3, LJ_DROGA, LJ_KWH, LJ_SZT, LJ_GODZ, LJ_AH, LJ_ILE };  // te listy są w pamięci modułu: nowe pozycje tylko na końcu

static const char *const LP_TXT[LP_ILE] = {"Wylaczony", "Webasto", "Pojazd", "Generator", "Kociol", "Palnik", "Woda", "Gaz", "Prad", "Odleglosc", "Klikacz +1", "Wlasny", "Miernik INA"};
static const char *const LZ_TXT[LZ_ILE] = {"IO35", "IO27", "IO22", "ekspander", "klawisz +1", "INA kanal 1", "INA kanal 2", "INA kanal 3"};
static const char *const LS_TXT[LS_ILE] = {"impulsy", "czas sygnalu", "wtrysk", "godziny pracy", "miernik"};
static const char *const LJ_TXT[LJ_ILE] = {"ml / l", "g / kg", "l / m3", "mm / m / km", "Wh / kWh", "sztuki", "godziny", "mAh / Ah"};
static const char *const LJ_MALA[LJ_ILE] = {"ml", "g", "l", "m", "Wh", "szt", "s", "mAh"};
static const char *const LJ_DUZA[LJ_ILE] = {"l", "kg", "m3", "km", "kWh", "szt", "h", "Ah"};
inline float lj_duza(int j) { return j == LJ_SZT ? 1 : j == LJ_GODZ ? 3600 : 1000; }  // ile bazowych w dużej jednostce
static const uint32_t LIC_FILTR[7] = {200, 1000, 2000, 5000, 20000, 50000, 200000};   // najkrótszy impuls, us

inline std::string lic_f(const char *wzor, double x) {
  char b[40];
  snprintf(b, sizeof(b), wzor, x);
  return b;
}
// ilość z dobraną jednostką: "93 ml", "0.64 l", "350 mm", "3.21 km"
inline std::string lic_ile(int j, double x) {
  if (std::isnan(x)) return "--";
  const double a = std::fabs(x), d = x / lj_duza(j), ad = std::fabs(d);
  if (j == LJ_SZT) return lic_f(std::fabs(x - std::round(x)) < 0.05 ? "%.0f szt" : "%.1f szt", x);
  if (j == LJ_GODZ) return lic_f("%.1f h", d);
  if (j == LJ_DROGA && a < 1) return lic_f("%.0f mm", x * 1000);
  if (j == LJ_DROGA && a < 1000) return lic_f(a < 100 ? "%.1f m" : "%.0f m", x);
  if (a < 100) return lic_f(a > 0 && a < 10 ? "%.1f " : "%.0f ", x) + LJ_MALA[j];
  return lic_f(ad < 100 ? "%.2f " : ad < 1000 ? "%.1f " : "%.0f ", d) + LJ_DUZA[j];
}
// tempo z jednostek bazowych na sekundę
inline std::string lic_tempo(int j, double na_s) {
  const double h = na_s * 3600 / lj_duza(j);
  if (j == LJ_AH) return h < 1 ? lic_f(h < 0.01 ? "%.1f mA" : "%.0f mA", h * 1000) : lic_f("%.2f A", h);
  if (j == LJ_KWH) return h < 1 ? lic_f("%.0f W", h * 1000) : lic_f("%.2f kW", h);
  if (j == LJ_SZT) return lic_f(h < 10 ? "%.1f /h" : "%.0f /h", h);
  if (j == LJ_M3) return h < 1 ? lic_f("%.0f l/h", h * 1000) : lic_f("%.2f m3/h", h);
  if (j == LJ_DROGA) return h < 1 ? lic_f("%.0f m/h", h * 1000) : lic_f("%.1f km/h", h);
  return lic_f(h < 10 ? "%.2f " : "%.1f ", h) + LJ_DUZA[j] + "/h";
}

// ---------------------------------------------------------------------
//  Zbocza sygnału -> impulsy i czas. Wołane z przerwania albo z odczytu ekspandera.
// ---------------------------------------------------------------------
struct LicOdczyt {
  uint32_t imp = 0, zakl = 0, zbocz = 0;
  uint64_t us = 0, us_zamk = 0;  // czas aktywny: razem z trwającym impulsem i tylko zakończone
  uint32_t dlug = 0, okres = 0;  // ostatni impuls i odstęp od poprzedniego, us
  int64_t ost = 0;               // koniec ostatniego impulsu
  bool akt = false;
};
class LicZbocza {
 public:
  uint32_t min_us = 5000, przerwa_us = 0;  // krótszy = zakłócenie; przerwa krótsza niż to nie kończy impulsu (moduły 230 V AC)
  void zeruj() { *this = LicZbocza{min_us, przerwa_us}; }
  LicZbocza() = default;
  LicZbocza(uint32_t m, uint32_t p) : min_us(m), przerwa_us(p) {}

  __attribute__((always_inline)) inline void zbocze(bool akt, int64_t t) {
    zbocz_++;
    if (!znany_) {  // stan zastany: czas się liczy, ale to nie nowy impuls
      znany_ = true;
      if (akt) trwa_ = zastany_ = true, od_ = t;
      return;
    }
    if (akt) {
      if (trwa_ && kon_) {
        if (t - kon_ < (int64_t) przerwa_us) {
          kon_ = 0;
          return;
        }
        zamknij_();
      }
      if (!trwa_) trwa_ = true, od_ = t;
    } else if (trwa_ && !kon_) {
      kon_ = t;
      if (!przerwa_us) zamknij_();
    }
  }
  LicOdczyt odczyt(int64_t t) {
    if (trwa_ && kon_ && t - kon_ >= (int64_t) przerwa_us) zamknij_();
    LicOdczyt o;
    o.imp = imp_, o.zakl = zakl_, o.zbocz = zbocz_, o.us = o.us_zamk = us_, o.dlug = dlug_, o.okres = okres_, o.ost = ost_;
    if (trwa_) {
      const int64_t d = (kon_ ? kon_ : t) - od_;
      if (d >= (int64_t) min_us) o.us += d, o.akt = true;
    }
    return o;
  }

 private:
  __attribute__((always_inline)) inline void zamknij_() {
    const int64_t d = kon_ - od_;
    if (d < (int64_t) min_us) {
      if (d > 0) zakl_++;
    } else {
      us_ += d;
      dlug_ = d > 0xFFFFFFFFLL ? 0xFFFFFFFFu : (uint32_t) d;
      if (!zastany_) {
        imp_++;
        if (ost_od_) okres_ = od_ - ost_od_ > 0xFFFFFFFFLL ? 0xFFFFFFFFu : (uint32_t) (od_ - ost_od_);
        ost_od_ = od_;
        ost_ = kon_;
      }
    }
    trwa_ = zastany_ = false;
    kon_ = 0;
  }
  bool znany_ = false, trwa_ = false, zastany_ = false;
  int64_t od_ = 0, kon_ = 0, ost_ = 0, ost_od_ = 0;
  uint64_t us_ = 0;
  uint32_t imp_ = 0, zakl_ = 0, zbocz_ = 0, dlug_ = 0, okres_ = 0;
};

// ---------------------------------------------------------------------
//  Ustawienia i stan jednego licznika
// ---------------------------------------------------------------------
struct LicUst {
  uint8_t wersja = 1, profil = LP_WYL, zrodlo = LZ_IO35, wejscie = 0;  // wejscie: P00-P17 ekspandera jako 0-15
  uint8_t sposob = LS_IMPULSY, jm = LJ_SZT, wysoki = 0, ac = 0;        // wysoki: 1 = działa stan wysoki; ac: moduł 230 V AC
  uint8_t wtryski = 4, filtr = 3, gps = 0, skal = 0;                   // skal: przelicznik sprawdzony (tabliczka albo kalibracja)
  uint16_t zwloka = 700, wolne = 0;                                    // us, o tyle później otwiera się wtryskiwacz
  float przel = 1, poprz = 0;                                          // poprz: przed ostatnią kalibracją
  float imp_obr = 1, gestosc = 0, zbiornik = 0, cena = 0;              // g/ml; zbiornik w bazowych; cena za dużą jednostkę
};
struct LicStan {
  uint8_t wersja = 1, pelna = 0;  // pelna: liczymy od zatankowania do pełna
  uint16_t wolne = 0;
  int32_t dzien = 0;              // numer dnia dla dni[0]
  uint32_t imp = 0, praca = 0, praca_dzis = 0, od_ts = 0;
  double razem = 0, od_zera = 0, od_pelna = 0, droga = 0, droga_dzis = 0, droga_pelna = 0;  // droga w metrach
  float zostalo = 0, dolane = 0;
  float dni[31] = {};
};

inline LicUst lic_profil(int p) {
  LicUst u;
  u.profil = p;
  auto ust = [&u](int zr, int sp, int jm, float przel, int filtr) { u.zrodlo = zr, u.sposob = sp, u.jm = jm, u.przel = przel, u.filtr = filtr; };
  switch (p) {
    case LP_WEBASTO: ust(LZ_IO35, LS_IMPULSY, LJ_LITRY, 0.028f, 3), u.gestosc = 0.84f; break;
    case LP_POJAZD: ust(LZ_IO35, LS_WTRYSK, LJ_LITRY, 250 / 60.0f, 0), u.gestosc = 0.745f, u.gps = 1; break;
    case LP_GENERATOR: ust(LZ_IO35, LS_PRACA, LJ_LITRY, 1000 / 3600.0f, 1), u.gestosc = 0.745f; break;
    case LP_KOCIOL: ust(LZ_EKSP, LS_CZAS, LJ_MASA, 5, 5), u.ac = 1; break;
    case LP_PALNIK: ust(LZ_EKSP, LS_CZAS, LJ_LITRY, 2000 / 3600.0f, 5), u.ac = 1, u.gestosc = 0.84f; break;
    case LP_WODA: ust(LZ_IO35, LS_IMPULSY, LJ_M3, 1, 4); break;
    case LP_GAZ: ust(LZ_IO35, LS_IMPULSY, LJ_M3, 10, 5); break;
    case LP_PRAD: ust(LZ_IO35, LS_IMPULSY, LJ_KWH, 1, 3); break;
    case LP_DROGA: ust(LZ_IO35, LS_IMPULSY, LJ_DROGA, 0.5f, 1); break;
    case LP_RECZNY: ust(LZ_KLAWISZ, LS_IMPULSY, LJ_SZT, 1, 3), u.skal = 1; break;
    case LP_MIERNIK: ust(LZ_INA1, LS_INA, LJ_AH, 1, 3), u.skal = 1; break;
    default: break;
  }
  return u;
}

class Licznik {
 public:
  LicUst u;
  LicStan s;
  static const int OKNO = 20;  // s, z tylu liczone jest tempo

  bool wl() const { return u.profil != LP_WYL && u.profil < LP_ILE; }
  bool ma_zbiornik() const { return u.zbiornik > 0 && ina() < 0; }  // przy mierniku "zbiornik" to pojemność baterii
  int ina() const { return u.zrodlo >= LZ_INA1 && u.zrodlo <= LZ_INA3 ? u.zrodlo - LZ_INA1 : -1; }  // kanał miernika albo -1
  bool paliwo() const { return u.jm == LJ_LITRY; }

  // nowy profil: nowe ustawienia, liczniki od zera
  void ustaw_profil(int p, uint32_t ts) {
    u = lic_profil(p);
    s = LicStan{};
    s.od_ts = ts;
    od_nowa();
  }
  void od_nowa() {  // zmiana źródła albo sposobu: poprzedni odczyt nie pasuje
    ma_ = false;
    for (float &x : okno_) x = 0;
    n_ = ile_ = 0;
    na_s = obroty = 0;
    kal_wl = false;
    prop = imin = imax = NAN;
  }

  void od_nowa_odczyt() { ma_ = false; }  // licznik impulsów ruszył od zera

  float na_s = 0, obroty = 0;  // tempo teraz (bazowe / s) i obr/min

  // co sekundę; dt w sekundach, teraz = zegar w us ten sam co w zboczach
  void tick(const LicOdczyt &o, float dt, int64_t teraz) {
    if (!wl() || dt <= 0) return;
    if (!ma_ || o.imp < p_.imp || o.us < p_.us) {
      p_ = o, ma_ = true;
      return;
    }
    const uint32_t di = o.imp - p_.imp;
    double x = 0;
    const bool chodzi = o.akt || di > 0 || (o.ost && teraz - o.ost < 2000000);
    switch (u.sposob) {
      case LS_IMPULSY: x = (double) di * u.przel; break;
      case LS_CZAS: x = (o.us - p_.us) / 1e6 * u.przel; break;
      case LS_WTRYSK: x = std::max(0.0, ((double) (o.us_zamk - p_.us_zamk) - (double) di * u.zwloka) / 1e6) * u.przel * u.wtryski; break;
      case LS_PRACA: x = chodzi ? dt * u.przel : 0; break;
    }
    p_ = o;
    dolicz(x, di);
    okno_[n_] = (float) x, okno_i_[n_] = (uint16_t) std::min<uint32_t>(di, 65535), n_ = (n_ + 1) % OKNO;
    if (ile_ < OKNO) ile_++;
    double sx = 0;
    uint32_t si = 0;
    for (int i = 0; i < ile_; i++) sx += okno_[i], si += okno_i_[i];
    if (u.sposob == LS_IMPULSY && si < 5) {  // rzadkie impulsy (gazomierz): z odstępu między nimi
      const float okr = o.okres / 1e6f, temu = o.ost ? (teraz - o.ost) / 1e6f : 1e9f;
      na_s = okr > 0 && temu < 3 * okr + 5 ? u.przel / std::max(okr, temu) : 0;
    } else {
      na_s = sx / (ile_ * dt);
      if (!chodzi) na_s = 0;
    }
    obroty = si && chodzi && u.imp_obr > 0 ? si / (ile_ * dt) * 60 / u.imp_obr : 0;
    if (na_s > 0 || chodzi) {
      prac_ += dt;
      const uint32_t c = (uint32_t) prac_;
      prac_ -= c;
      s.praca += c, s.praca_dzis += c;
    }
  }
  // Miernik INA (v0.86): główna ilość w wybranej jednostce, a pola "droga" trzymają drugą (Wh przy Ah, mAh przy Wh).
  // s.praca = sekundy pomiaru od wyzerowania.
  float imin = NAN, imax = NAN;  // mA od wyzerowania albo włączenia modułu
  void tick_ina(float ma, float v, float dt) {
    if (!wl() || dt <= 0 || std::isnan(ma) || std::isnan(v)) return;
    const double q = ma * (double) dt / 3600, e = q * v / 1000;
    const bool ah = u.jm == LJ_AH;
    na_s = (float) ((ah ? q : e) / dt);
    dolicz(ah ? q : e, 0);
    dodaj_droge(ah ? e : q);
    if (!(ma >= imin)) imin = ma;
    if (!(ma <= imax)) imax = ma;
    prac_ += dt;
    const uint32_t c = (uint32_t) prac_;
    prac_ -= c;
    s.praca += c;
    if (ma > 1) s.praca_dzis += c;
  }
  double mah_razem() const { return u.jm == LJ_AH ? s.razem : s.droga; }
  double wh_razem() const { return u.jm == LJ_AH ? s.droga : s.razem; }
  double mah_od_zera() const { return u.jm == LJ_AH ? s.od_zera : s.droga_pelna; }
  double wh_od_zera() const { return u.jm == LJ_AH ? s.droga_pelna : s.od_zera; }
  float srednio_ma() const { return s.praca ? (float) (mah_od_zera() * 3600 / s.praca) : NAN; }

  void dolicz(double x, uint32_t imp) {
    s.imp += imp;
    if (kal_wl) kal_il += x, kal_imp += imp;
    if (x == 0) return;
    s.razem += x, s.od_zera += x, s.od_pelna += x, s.dni[0] += (float) x;
    if (ma_zbiornik()) s.zostalo -= (float) x;  // poniżej zera: tyle ponad to, co powinno być
    zmiana = true;
  }
  // klawisz +1 / -1
  void reczny(int o) {
    if (o < 0 && s.dni[0] < u.przel) return;
    dolicz(o * (double) u.przel, 0);
    s.imp += o;
    zmiana = true;
  }
  void dodaj_droge(double m) {
    if (m <= 0) return;
    s.droga += m, s.droga_dzis += m, s.droga_pelna += m;
    zmiana = true;
  }
  // litry na 100 km od pełnego baku; za krótka trasa = brak
  float na_100() const { return paliwo() && s.droga_pelna >= 1000 ? (float) (s.od_pelna / s.droga_pelna * 100) : NAN; }  // ml/m * 100 = l/100 km

  // d = numer dnia; true = zaczął się nowy dzień (poprzedni jest w dni[1])
  bool nowy_dzien(int32_t d) {
    if (!s.dzien) return s.dzien = d, zmiana = true, false;
    const int32_t r = d - s.dzien;
    if (r <= 0) return false;  // zegar cofnięty: nic nie przesuwamy
    for (int i = 30; i >= 0; i--) s.dni[i] = i >= r ? s.dni[i - r] : 0;
    s.dzien = d, s.praca_dzis = 0, s.droga_dzis = 0;
    return zmiana = true;
  }
  double z_dni(int ile) const {
    double x = 0;
    for (int i = 0; i < ile && i < 31; i++) x += s.dni[i];
    return x;
  }
  float koszt(double x) const {
    if (u.jm == LJ_AH) return u.cena > 0 && s.razem > 0 ? (float) (x * s.droga / s.razem / 1000 * u.cena) : NAN;  // cena jest za kWh
    return koszt_(x);
  }
  float koszt_(double x) const { return u.cena > 0 ? (float) (x / lj_duza(u.jm) * u.cena) : NAN; }
  float godzin_zapasu() const { return ma_zbiornik() && na_s > 0 && s.zostalo > 0 ? s.zostalo / na_s / 3600 : NAN; }
  void zeruj(uint32_t ts) {
    s.od_zera = 0, s.od_ts = ts, zmiana = true;
    if (ina() >= 0) s.droga_pelna = 0, s.praca = 0, imin = imax = NAN;
  }

  // ---- kalibracja próbą: miarka, waga, znana odległość ----
  bool kal_wl = false;
  double kal_il = 0;
  uint32_t kal_imp = 0;
  void kal_start() { kal_wl = true, kal_il = 0, kal_imp = 0; }
  // prawdziwa ilość (bazowa) -> nowy przelicznik, NAN = za mało danych
  float kal_wynik(double prawda) const {
    if (prawda <= 0 || kal_il <= 0 || (u.sposob == LS_IMPULSY && kal_imp < 1)) return NAN;
    return (float) (u.przel * prawda / kal_il);
  }
  bool kal_malo() const { return u.sposob == LS_IMPULSY && kal_imp < 50; }  // niepewność powyżej 2 %
  void przelicznik(float n) {
    if (std::isnan(n) || n <= 0) return;
    u.poprz = u.przel, u.przel = n, u.skal = 1;
    kal_wl = false;
    prop = NAN;
  }
  void cofnij() {
    if (u.poprz > 0) std::swap(u.przel, u.poprz);
  }

  // ---- tankowanie; x = ile wlano (bazowe, 0 = nie wiadomo) ----
  float prop = NAN, prop_proc = 0;  // proponowany przelicznik i różnica w %
  void tankuj(double x, bool do_pelna) {
    prop = NAN;
    if (do_pelna) {
      const double w = x + s.dolane;
      const double min = std::max(2000.0, u.zbiornik * 0.15);
      if (s.pelna && x > 0 && s.od_pelna >= min && w >= min) {
        const double r = w / s.od_pelna;
        if (r > 0.33 && r < 3 && std::fabs(r - 1) >= 0.01) prop = (float) (u.przel * r), prop_proc = (float) ((r - 1) * 100);
      }
      s.zostalo = u.zbiornik;
      // między tankowaniami bez podanej ilości nie ma czego porównać
      s.pelna = 1;
      s.od_pelna = s.droga_pelna = 0;
      s.dolane = 0;
    } else if (x > 0) {
      s.zostalo = std::min<double>(u.zbiornik, std::max(0.0f, s.zostalo) + x);
      s.dolane += (float) x;
    }
    zmiana = true;
  }

  bool zmiana = false;  // jest co zapisać

  // po wczytaniu z pamięci albo z karty
  bool napraw() {
    auto zly = [](float x, float a, float b) { return !(x >= a && x <= b); };
    if (u.wersja != 1 || u.profil >= LP_ILE || u.zrodlo >= LZ_ILE || u.sposob >= LS_ILE || u.jm >= LJ_ILE || u.filtr >= 7 || u.wejscie > 15 ||
        zly(u.przel, 1e-6f, 1e7f) || zly(u.poprz, 0, 1e7f) || zly(u.imp_obr, 0.01f, 10000) || zly(u.gestosc, 0, 30) || zly(u.zbiornik, 0, 1e9f) || zly(u.cena, 0, 1e6f))
      return u = LicUst{}, false;
    if ((ina() >= 0) != (u.sposob == LS_INA) || (ina() >= 0 ? u.jm != LJ_AH && u.jm != LJ_KWH : u.jm == LJ_AH)) return u = LicUst{}, false;
    u.wtryski = std::min<int>(16, std::max<int>(1, u.wtryski));
    if (u.zwloka > 5000) u.zwloka = 700;
    return true;
  }
  std::string tekst() const {
    char b[180];
    snprintf(b, sizeof(b), "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%.7g,%.7g,%.7g,%.7g,%.7g", u.profil, u.zrodlo, u.wejscie, u.sposob, u.jm, u.wysoki, u.ac, u.wtryski, u.filtr,
             u.gps, u.skal, u.zwloka, u.przel, u.imp_obr, u.gestosc, u.zbiornik, u.cena);
    return b;
  }
  bool z_tekstu(const char *t) {
    int c[12];
    float f[5];
    if (sscanf(t, "%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%f,%f,%f,%f,%f", c, c + 1, c + 2, c + 3, c + 4, c + 5, c + 6, c + 7, c + 8, c + 9, c + 10, c + 11, f, f + 1, f + 2, f + 3, f + 4) != 17) return false;
    for (int i = 0; i < 11; i++)
      if (c[i] < 0 || c[i] > 255) return false;
    if (c[11] < 0 || c[11] > 5000) return false;
    const LicUst stare = u;
    u = LicUst{};
    u.profil = c[0], u.zrodlo = c[1], u.wejscie = c[2], u.sposob = c[3], u.jm = c[4], u.wysoki = c[5] != 0, u.ac = c[6] != 0, u.wtryski = c[7], u.filtr = c[8], u.gps = c[9] != 0;
    u.skal = c[10] != 0, u.zwloka = c[11], u.przel = f[0], u.imp_obr = f[1], u.gestosc = f[2], u.zbiornik = f[3], u.cena = f[4];
    if (!napraw()) return u = stare, false;
    od_nowa();
    return true;
  }

 private:
  bool ma_ = false;
  LicOdczyt p_;
  float okno_[OKNO] = {};
  uint16_t okno_i_[OKNO] = {};
  int n_ = 0, ile_ = 0;
  float prac_ = 0;
};

static const int LICZNIKOW = 2;
inline Licznik liczniki[LICZNIKOW];

}  // namespace kolaj
