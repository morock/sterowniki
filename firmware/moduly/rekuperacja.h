// =====================================================================
//  EspTool 2,8" - rola Rekuperacja (przeniesiona z KolajTool Rekuperator 3,5" v0.12)
//
//  Tryby: 0 = Auto (przekaźniki rozwarte, rekuperator pracuje wg własnego sterownika),
//         1..3 = bieg, 4 = OFF (przekaźnik zasilania).
//  Przekaźniki na ekspanderze PCF8575 (I2C: SDA IO16, SCL IO17), sterowane stanem niskim:
//    P00 bieg 1, P01 bieg 2, P02 bieg 3, P03 zasilanie - na styk NC, więc załączony = rekuperator
//    wyłączony; przy awarii modułu albo ekspandera rekuperator dalej pracuje.
//  Dopóki w ustawieniach nie ma potwierdzenia "Przekazniki: TAK", nic nie jest przełączane.
//  Zawsze najwyżej jeden bieg, między biegami 0,5 s przerwy.
//
//  Harmonogram zmienia tryb tylko w chwili przejścia, ręczna zmiana działa do następnej pozycji.
//  Wietrzenie: bieg 2 albo 3 przez godzinę. Boost: wilgotność wyciągu powyżej progu = bieg 3,
//  powrót po 5 minutach 5 % poniżej progu.
// =====================================================================
#pragma once
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include "jezyk.h"
#include "nvs.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "akwarium.h"
#include "dziennik.h"
#include "wejscia.h"

namespace kolaj {

static const int HARM_N = 6;
static const int TRYB_OFF = 4;
static const int REK_PUNKTOW = 4;
static const int REK_CIS = REK_PUNKTOW;  // punkt "ciśnienie" na wykresie (rekuperator bez ekranu od 0.2.2), wartości x10
enum PunktRek { PR_CZERPNIA, PR_NAWIEW, PR_WYCIAG, PR_WYRZUT };
static const char *const PUNKT_TXT[REK_PUNKTOW] = {"Czerpnia", "Nawiew", "Wyciag", "Wyrzut"};
// skąd pomiar: brak, DHT na IO22 / IO27, DS1..DS4 (numer - 1 = numer czujnika w historii)
static const int ZRODEL = 7;
static const char *const ZRODLO_TXT[ZRODEL] = {"-", "DHT IO22", "DHT IO27", "DS1", "DS2", "DS3", "DS4"};

// ekran parametrów tam, gdzie jest na niego miejsce (zwykły program 2,8" ma już pełną pamięć)
#if defined(Z_BME) || defined(PLYTKA35) || defined(PLYTKA35R) || defined(PLYTKA43) || defined(PLYTKA7)
#define Z_REK_OT
#endif
#ifdef Z_REK_OT
// v0.80: rekuperator z OpenTherm ma 5 biegów; tryb 5 i 6 = biegi 4 i 5 (4 to od początku OFF)
static const int TRYB_MAX = 6;
inline const char *tryb_txt(int t) {
  static const char *const T[7] = {"Auto", "Bieg 1", "Bieg 2", "Bieg 3", "OFF", "Bieg 4", "Bieg 5"};
  return t < 0 ? "-- wyl --" : t <= TRYB_MAX ? T[t] : "?";
}
#else
static const int TRYB_MAX = TRYB_OFF;
inline const char *tryb_txt(int t) {
  static const char *const T[5] = {"Auto", "Bieg 1", "Bieg 2", "Bieg 3", "OFF"};
  return t < 0 ? "-- wyl --" : t <= 4 ? T[t] : "?";
}
#endif
inline std::string hhmm(int m) { return esphome::str_sprintf("%02d:%02d", (m / 60) % 24, m % 60); }

struct RekUst {
  uint32_t magic;
  uint8_t zrodlo[REK_PUNKTOW];
  int16_t przeplyw[3];
  uint8_t boost_wl, harm_wl;
  float prog_boost, prog_obl;
  int16_t harm_godz[HARM_N];  // minuty od północy
  int8_t harm_tryb[HARM_N];   // -1 = pozycja nieużywana
  uint8_t przekazniki;        // potwierdzone podłączenie przekaźników
  uint8_t tryb, ost_bieg;
};
static const uint32_t REK_MAGIC = 0x52454B31;  // "REK1"

struct RekPunkt {
  float t, h, tmin, tmax;
};
// to, co widać na ekranie; w całości idzie do modułów, które pokazują rekuperację
struct RekDane {
  RekPunkt p[REK_PUNKTOW];
  RekUst u;
  float sprawnosc;
  uint32_t wietrz_s;                     // ile sekund wietrzenia zostało
  uint8_t wietrz, boost, obl, ekspander;  // wietrz = bieg wietrzenia (0 = nie)
  uint32_t sol[2], ost_polecenie, ost_wynik;  // podpisywanie poleceń (synchro.h)
};
// v0.27+: dodatki do RekDane w osobnym pakiecie (S_REKX), żeby starsze moduły dalej rozumiały S_REK.
// Wysyła rekuperator ESP32 bez ekranu (esphome-czujniki/rek_siec.h): BMP i jego własne źródła pomiarów.
static const int REK_ZRODEL_MAX = 12;
struct RekDod {
  float bmp_t, bmp_p;              // BMP180 / BMP280 przy rekuperatorze (NAN = brak)
  uint8_t zrodel;                  // ile źródeł ma rekuperator (0 = numery jak ZRODLO_TXT tego programu)
  uint8_t zr[REK_PUNKTOW];         // numer źródła każdego punktu (gdy zrodel > 0)
  uint8_t co2[2];                  // v0.80: CO2 w pokoju, ppm, młodszy bajt pierwszy; 0 = brak
  uint8_t rez;
  char nazwy[REK_ZRODEL_MAX][10];  // nazwy źródeł do listy wyboru
};
static_assert(sizeof(RekDod) == 136, "RekDod - taki sam w esphome-czujniki/rek_siec.h");
// v0.79: pełne odczyty rekuperatora przez OpenTherm (S_REKOT); -32768 i 255 = brak danych
struct RekOt {
  int16_t dwor, dom;                // x10 °C
  int16_t nawiew, wywiew;           // m3/h
  int16_t cisn_naw, cisn_wyw;       // Pa
  int16_t u[3];                     // nastawy U1-U3, m3/h
  uint8_t moc, zadane;              // %
  uint8_t kod, komunikat, mroz, stan;  // ID 72, TSP 54, TSP 68, ID 70 (bit 0 usterka, bit 5 filtr)
  uint8_t flagi, rez;               // bit 0 łączność, bit 1 rekuperator przyjmuje bieg
  uint8_t m3h45[2];                 // v0.80: przepływy biegów 4 i 5, m3/h; 0 = tylko 3 biegi
  uint32_t dobre, zle;
};
static_assert(sizeof(RekOt) == 36, "RekOt");
// punkty wykresu z OpenTherm (0.79 / 0.4.4): ciśnienie nawiewu, wywiewu (Pa) i przepływ nawiewu (m3/h), wartości x10 jak ciśnienie powietrza
static const int REK_OT0 = REK_PUNKTOW + 1, REK_OT_ILE = 3;
inline int16_t rek_ot_punkt(const RekOt &o, int i) { return i == 0 ? o.cisn_naw : i == 1 ? o.cisn_wyw : o.nawiew; }
inline void rek_dod_puste(RekDod &x) {
  memset(&x, 0, sizeof(x));
  x.bmp_t = x.bmp_p = NAN;
}

// Pozycja harmonogramu obowiązująca o minucie m; -1 = brak pozycji
inline int harm_teraz(const RekUst &u, int m, int &od, int &nast, int &nast_tryb) {
  int best = -1, ost = -1, n = -1, pierw = -1;
  for (int i = 0; i < HARM_N; i++) {
    if (u.harm_tryb[i] < 0) continue;
    int g = u.harm_godz[i];
    if (g <= m && (best < 0 || g > u.harm_godz[best])) best = i;
    if (ost < 0 || g > u.harm_godz[ost]) ost = i;
    if (g > m && (n < 0 || g < u.harm_godz[n])) n = i;
    if (pierw < 0 || g < u.harm_godz[pierw]) pierw = i;
  }
  if (best < 0) best = ost;  // przed pierwszą pozycją dnia obowiązuje ostatnia z wczoraj
  if (best < 0) return -1;
  if (n < 0) n = pierw;
  od = u.harm_godz[best];
  nast = u.harm_godz[n];
  nast_tryb = u.harm_tryb[n];
  return u.harm_tryb[best];
}
inline int nastepny_tryb(int t, bool piec = false) {  // piec = 5 biegów
  if (t == 3 && piec) return TRYB_OFF + 1;
  return t == -1 ? TRYB_OFF : t == TRYB_OFF ? 0 : t == 3 || t == TRYB_MAX ? -1 : t + 1;
}

// polecenia (ekran tego modułu, Home Assistant, inne moduły)
// v0.27+: ustawienia z innego modułu: P_REK_ZRODLO (ts = punkt), P_REK_PRZEPLYW (ts = bieg 0..2),
// P_REK_BOOST_WL, P_REK_PROG_BOOST, P_REK_PROG_OBL
enum PolecenieRek { P_REK_TRYB = 10, P_REK_WIETRZ, P_REK_ON, P_REK_HARM_WL, P_REK_HARM, P_REK_ZRODLO, P_REK_PRZEPLYW,
                    P_REK_BOOST_WL, P_REK_PROG_BOOST, P_REK_PROG_OBL, P_REK_HIST, P_REK_KONIEC };  // P_REK_HIST: ts = punkt

class Rekuperator {
 public:
  RekDane d{};
  RekDod dod = [] { RekDod x; rek_dod_puste(x); return x; }();  // podgląd: dodatki z rekuperatora w sieci
#ifdef Z_REK_OT
  RekOt ot{};
  uint32_t ot_kiedy = 0;  // 0 = pokazywany rekuperator nie ma OpenTherm
  bool ot_jest(uint32_t ms) const { return ot_kiedy && ms - ot_kiedy < 10000; }
  bool piec_biegow() const { return ot_kiedy && ot.m3h45[0]; }
  int co2() const { return dod.co2[0] | dod.co2[1] << 8; }  // 0 = brak
  int m3h(int b) const { return b > 3 ? ot.m3h45[b - 4] : d.u.przeplyw[b - 1]; }  // bieg 1-5
#else
  bool piec_biegow() const { return false; }
#endif
  std::function<void(Kat, const std::string &)> log;
  bool zmiana = false;

  void init() {
    nvs_handle_t h;
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_rek", NVS_READONLY, &h) == ESP_OK) {
      size_t rozm = sizeof(RekUst);
      ok = nvs_get_blob(h, "ust", &d.u, &rozm) == ESP_OK && rozm == sizeof(RekUst) && d.u.magic == REK_MAGIC;
      nvs_close(h);
    }
    if (!ok) {
      memset(&d.u, 0, sizeof(d.u));
      d.u.magic = REK_MAGIC;
      // domyślnie: wilgotność (boost) z wyciągu na IO22, pozostałe temperatury z DS18B20 na IO27
      const uint8_t Z[REK_PUNKTOW] = {3, 4, 1, 5};
      const int16_t P[3] = {70, 100, 150}, G[HARM_N] = {480, 840, 1080, 1200, 0, 0};
      const int8_t T[HARM_N] = {1, 2, 1, 4, -1, -1};
      memcpy(d.u.zrodlo, Z, sizeof(Z));
      memcpy(d.u.przeplyw, P, sizeof(P));
      memcpy(d.u.harm_godz, G, sizeof(G));
      memcpy(d.u.harm_tryb, T, sizeof(T));
      d.u.boost_wl = 1;
      d.u.harm_wl = 0;  // włącza użytkownik
      d.u.prog_boost = 70;
      d.u.prog_obl = 1;
    }
    for (auto &p : d.p) p.t = p.h = p.tmin = p.tmax = NAN;
    d.sprawnosc = NAN;
    if (d.u.tryb > TRYB_OFF) d.u.tryb = 0;
    przekazniki(esphome::millis());  // stan wyjść gotowy przed pierwszym zapisem do ekspandera
  }
  void zmien() {  // ustawienia zapisują się 10 s po ostatniej zmianie
    zapis_za_ = 10;
    zmiana = true;
  }
  void zapisz() {
    if (!zapis_za_) return;
    zapis_za_ = 0;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_rek", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "ust", &d.u, sizeof(d.u));
    nvs_commit(h);
    nvs_close(h);
  }

  int przeplyw() const {  // Auto: sterownik rekuperatora bez sygnału = bieg 1
    if (d.u.tryb == TRYB_OFF) return 0;
    #ifdef Z_REK_OT
    if (piec_biegow()) return m3h(d.u.tryb > TRYB_OFF ? d.u.tryb - 1 : d.u.tryb ? d.u.tryb : 2);
    #endif
    return d.u.przeplyw[d.u.tryb && d.u.tryb < TRYB_OFF ? d.u.tryb - 1 : 0];
  }
  // szacunek z pomiarów Renovent HR Small 180: 80 m3/h ~36 W, 105 ~52 W, 150 ~80 W
  float moc() const { return przeplyw() <= 0 ? 0 : std::max(5.0f, 0.63f * przeplyw() - 14.0f); }

  // t, w: 6 czujników jak w historii (0, 1 = DHT, 2..5 = DS)
  void tick(const float *t, const float *w, time_t teraz, bool czas_ok) {
    teraz_ = teraz;
    czas_ok_ = czas_ok;
    for (int i = 0; i < REK_PUNKTOW; i++) {
      RekPunkt &p = d.p[i];
      int z = czujnik(i);
      p.t = z < 0 ? NAN : t[z];
      p.h = z < 0 || z > 1 ? NAN : w[z];
      if (czas_ok && licznik_ % 10 == 0) {
        auto x = z < 0 ? pogoda::Wynik{} : pogoda::historia.dzis(z, teraz);
        p.tmin = x.t_ok ? x.tmin : NAN;
        p.tmax = x.t_ok ? x.tmax : NAN;
      }
    }
    float tc = d.p[PR_CZERPNIA].t, tn = d.p[PR_NAWIEW].t, tw = d.p[PR_WYCIAG].t;
    d.sprawnosc = std::isnan(tc) || std::isnan(tn) || std::isnan(tw) || fabsf(tw - tc) < 3.0f ? NAN : (tn - tc) / (tw - tc) * 100.0f;

    float wy = d.p[PR_WYRZUT].t;
    bool obl = !std::isnan(wy) && wy < d.u.prog_obl + (d.obl ? 0.5f : 0.0f);
    if (obl != (bool) d.obl) {
      d.obl = obl;
      loguj_(obl ? K_ALARM : K_OK, obl ? esphome::str_sprintf("Ryzyko oblodzenia: wyrzut %.1f", wy) : std::string(TL("Koniec ryzyka oblodzenia")));
    }
    d.ekspander = wejscia.adres;

    if (d.wietrz) {
      if (d.wietrz_s > 0) d.wietrz_s--;
      if (!d.wietrz_s) koniec_wietrzenia_();
    }
    if (licznik_ % 30 == 5) {
      harmonogram_();
      boost_();
    }
    if (czas_ok && licznik_ % 600 == 30) csv_();
    licznik_++;
    if (zapis_za_ == 1) zapisz();
    else if (zapis_za_ > 1) zapis_za_--;
  }

  // numer czujnika w historii dla punktu; -1 = brak
  int czujnik(int punkt) const {
    if (punkt >= REK_PUNKTOW) return -1;
    int z = d.u.zrodlo[punkt];
    return z > 0 && z < ZRODEL ? z - 1 : -1;
  }

  // true = przyjęte. ts: dla P_REK_HARM nr pozycji * 65536 + godzina w minutach
  bool wykonaj(int co, float v, uint32_t ts, const std::string &kto) {
    int n = (int) lroundf(v);
    switch (co) {
      case P_REK_TRYB:
        if (n < 0 || n > TRYB_OFF) return false;
        d.boost = d.wietrz = 0;
        loguj_(K_INFO, (n == 0 ? std::string(TL("Auto - sterownik rekuperatora")) : n == TRYB_OFF ? std::string(TL("Rekuperator OFF"))
                               : esphome::str_sprintf("Bieg %d - %d m3/h", n, d.u.przeplyw[n - 1])) + " (" + kto + ")");
        ustaw_(n);
        return true;
      case P_REK_ON:
        if (d.u.tryb != TRYB_OFF) return true;
        loguj_(K_INFO, TL("Rekuperator ON (") + kto + ")");
        ustaw_(d.u.ost_bieg);
        return true;
      case P_REK_WIETRZ:
        if (n != 2 && n != 3) return false;
        if (d.wietrz == n) {  // drugie kliknięcie kończy
          koniec_wietrzenia_();
          return true;
        }
        if (!d.wietrz) przed_ = d.boost ? przed_boost_ : d.u.tryb;
        d.boost = 0;
        d.wietrz = n;
        d.wietrz_s = 3600;
        loguj_(K_INFO, esphome::str_sprintf("Wietrzenie: bieg %d na 1 h (", n) + kto + ")");
        ustaw_(n);
        return true;
      case P_REK_HARM_WL:
        d.u.harm_wl = n ? 1 : 0;
        harm_ost_ = -2;
        loguj_(K_INFO, std::string(TL("Harmonogram ")) + (n ? TL("wlaczony (") : TL("wylaczony (")) + kto + ")");
        zmien();
        return true;
      case P_REK_HARM: {
        int i = ts >> 16, g = ts & 0xFFFF;
        if (i >= HARM_N || g >= 1440 || n < -1 || n > TRYB_OFF) return false;
        d.u.harm_godz[i] = g;
        d.u.harm_tryb[i] = n;
        harm_ost_ = -2;
        zmien();
        return true;
      }
      case P_REK_ZRODLO:
        if (ts >= REK_PUNKTOW || n < 0 || n >= ZRODEL) return false;
        d.u.zrodlo[ts] = n;
        loguj_(K_INFO, std::string(TL(PUNKT_TXT[ts])) + ": " + ZRODLO_TXT[n] + " (" + kto + ")");
        zmien();
        return true;
      case P_REK_PRZEPLYW:
        if (ts > 2 || n < 30 || n > 400) return false;
        d.u.przeplyw[ts] = n;
        zmien();
        return true;
      case P_REK_BOOST_WL:
        d.u.boost_wl = n ? 1 : 0;
        loguj_(K_INFO, std::string("Boost ") + (n ? TL("wlaczony (") : TL("wylaczony (")) + kto + ")");
        zmien();
        return true;
      case P_REK_PROG_BOOST:
        if (v < 50 || v > 95) return false;
        d.u.prog_boost = v;
        zmien();
        return true;
      case P_REK_PROG_OBL:
        if (v < -5 || v > 5) return false;
        d.u.prog_obl = v;
        zmien();
        return true;
    }
    return false;
  }

  // co 200 ms: wyjścia ekspandera (stan niski = przekaźnik załączony)
  void przekazniki(uint32_t ms) {
    uint16_t cel = 0xFFFF;
    if (d.u.przekazniki) {
      if (d.u.tryb == TRYB_OFF) cel &= ~(1u << 3);
      else if (d.u.tryb >= 1) cel &= ~(1u << (d.u.tryb - 1));
    }
    uint16_t jest = wejscia.wyjscia;
    if (cel == jest) return;
    const uint16_t BIEGI = 0x0007;
    if ((jest & BIEGI) != BIEGI) {  // najpierw rozłączenie poprzedniego biegu i przerwa
      wejscia.wyjscia = jest | BIEGI;
      przerwa_od_ = ms ? ms : 1;
      return;
    }
    if (przerwa_od_ && ms - przerwa_od_ < 500) return;
    przerwa_od_ = 0;
    wejscia.wyjscia = cel;
  }

  bool alarm() const { return d.obl || (d.u.przekazniki && !d.ekspander && licznik_ > 10); }
  std::string skrot() const {
    if (d.u.przekazniki && !d.ekspander && licznik_ > 10) return TL("ekspander przekaznikow nie odpowiada");
    if (d.obl) return esphome::str_sprintf("ryzyko oblodzenia, wyrzut %.1f°", d.p[PR_WYRZUT].t);
    std::string t = d.wietrz ? esphome::str_sprintf("wietrzenie %d", d.wietrz) : std::string(TL(tryb_txt(d.u.tryb)));
    if (d.boost) t = "boost";
    if (!std::isnan(d.sprawnosc)) t += esphome::str_sprintf(", odzysk %.0f%%", d.sprawnosc);
    if (!std::isnan(d.p[PR_NAWIEW].t)) t += esphome::str_sprintf(", nawiew %.0f°", d.p[PR_NAWIEW].t);
    return t;
  }

 private:
  void loguj_(Kat k, const std::string &t) {
    zmiana = true;
    if (log) log(k, t);
  }
  void ustaw_(int tryb) {
    d.u.tryb = tryb;
    if (tryb != TRYB_OFF) d.u.ost_bieg = tryb;
    zmien();
  }
  int minuta_() const {
    struct tm a;
    localtime_r(&teraz_, &a);
    return a.tm_hour * 60 + a.tm_min;
  }
  void koniec_wietrzenia_() {
    if (!d.wietrz) return;
    d.wietrz = 0;
    d.wietrz_s = 0;
    int cel = przed_, od, n, nt;
    if (d.u.harm_wl && czas_ok_) {
      int m = harm_teraz(d.u, minuta_(), od, n, nt);
      if (m >= 0) cel = harm_ost_ = m;
    }
    loguj_(K_INFO, std::string(TL("Koniec wietrzenia - ")) + TL(tryb_txt(cel)));
    ustaw_(cel);
  }
  void harmonogram_() {
    if (!d.u.harm_wl || !czas_ok_) return;
    int od = 0, n, nt, m = harm_teraz(d.u, minuta_(), od, n, nt);
    if (m < 0 || m == harm_ost_) return;
    harm_ost_ = m;
    loguj_(K_INFO, TL("Harmonogram ") + hhmm(od) + ": " + TL(tryb_txt(m)));
    if (d.wietrz) return;  // po wietrzeniu i tak wróci do harmonogramu
    if (d.boost && m != TRYB_OFF) {
      przed_boost_ = m;
      return;
    }
    d.boost = 0;
    ustaw_(m);
  }
  void boost_() {
    if (!d.u.boost_wl) {
      if (d.boost) {
        d.boost = 0;
        ustaw_(przed_boost_);
      }
      return;
    }
    float h = d.p[PR_WYCIAG].h;
    if (std::isnan(h) || d.u.tryb == TRYB_OFF || d.wietrz) return;
    if (!d.boost) {
      if (h < d.u.prog_boost || d.u.tryb == 3) return;
      przed_boost_ = d.u.tryb;
      d.boost = 1;
      boost_n_ = 0;
      loguj_(K_INFO, esphome::str_sprintf("Boost: wilgotnosc %.0f%% - bieg 3", h));
      ustaw_(3);
    } else if (h >= d.u.prog_boost - 5) {
      boost_n_ = 0;
    } else if (++boost_n_ >= 10) {  // 10 x 30 s
      d.boost = 0;
      loguj_(K_INFO, std::string(TL("Koniec boost - ")) + TL(tryb_txt(przed_boost_)));
      ustaw_(przed_boost_);
    }
  }
  void csv_() {
    if (!pogoda::sd.ok()) return;
    struct tm a;
    localtime_r(&teraz_, &a);
    char c[24];
    strftime(c, sizeof(c), "%Y-%m-%d;%H:%M", &a);
    auto l = [](float x) { return std::isnan(x) ? std::string(";") : esphome::str_sprintf(";%.1f", x); };
    std::string w = std::string(";") + tryb_txt(d.u.tryb) + esphome::str_sprintf(";%d", przeplyw()) + l(d.sprawnosc);
    for (const auto &p : d.p) w += l(p.t) + l(p.h);
    for (char &x : w)
      if (x == '.') x = ',';
    pogoda::sd.dopisz(std::string(pogoda::SD_KATALOG) + "/rekuperacja.csv", std::string(c) + w + "\n",
                      "data;czas;tryb;m3/h;odzysk %;czerpnia C;wilg %;nawiew C;wilg %;wyciag C;wilg %;wyrzut C;wilg %\n");
  }

  time_t teraz_ = 0;
  bool czas_ok_ = false;
  uint32_t licznik_ = 0, przerwa_od_ = 0;
  int zapis_za_ = 0, harm_ost_ = -2, przed_ = 0, przed_boost_ = 0, boost_n_ = 0;
};
inline Rekuperator rek;

}  // namespace kolaj
