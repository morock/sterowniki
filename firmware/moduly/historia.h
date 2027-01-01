// =====================================================================
//  EspTool Pogodynka - historia pomiarów (min / max / średnia) z 7 dni
//  (na bazie KolajTool v0.15)
//
//  Dla każdego czujnika 168 "kubełków" godzinowych: min, max (z minutą,
//  kiedy wystąpiły), suma i liczba próbek -> średnia. 4,7 KB na czujnik.
//  v0.42: zapis zwarty (Zwarte) - 1,7 KB na czujnik, z wilgotnością 3,4 KB;
//  oba zapisy we flashu są czytane.
//  v0.43: zapis zwarty zostaje we flashu, a w RAM są tylko bieżąca godzina i suma dzisiejszych.
//  Resztę czyta się na chwilę (wykres, wczoraj, 7 dni) i po 3 s bez pytań zwalnia.
//  Do wyłączenia w Ustawienia -> RAM (oszcz.h): wtedy cała historia jest w RAM, w pełnym zapisie.
//  Płytka nie ma PSRAM, więc RAM jest cenny - dłuższa historia jest w CSV na karcie SD.
//  Do flash (NVS) zapis raz na godzinę i przed restartem.
//
//  v0.52: starsze niż 7 dni zostają jako odcinki po 6 godzin (Miesiac, 1,2 KB na wielkość), tylko we flashu.
//
//  Okresy: Dziś (od północy), Wczoraj, 24h, 3 dni, 7 dni, 30 dni; v0.95: max i min od resetu (Rekordy).
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <string>
#include "jezyk.h"
#include "nvs.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/helpers.h"
#include "lvgl.h"
#ifndef BEZ_EKRANU  // KC868-A16 (firmware/czujniki): same obliczenia, bez wykresów LVGL
#include "motywy.h"
#include "duzy.h"
#endif
#include "pamiec.h"
#include "oszcz.h"
#include "pogoda.h"

namespace pogoda {

static const char *const TAG_H = "historia";
static const int GODZIN = 168;  // 7 dni
static const int OKRESOW = 6;
static const char *const OKRESY_TXT[OKRESOW] = {"Dzis", "Wczoraj", "24h", "3d", "7d", "30d"};

struct Kubel {
  uint32_t godzina;  // czas/3600; 0 = pusty
  int32_t tsum, hsum;
  int16_t tmin, tmax, hmin, hmax;  // wartości x10
  uint16_t n_t, n_h;
  uint8_t m_tmin, m_tmax, m_hmin, m_hmax;  // minuta wystąpienia
};

// v0.42: jedna wielkość (temperatura albo wilgotność) z 7 dni
struct Zwarte {
  uint32_t ost;  // najnowsza godzina; starsze niż ost - 167 nie istnieją
  struct Pol {
    int16_t min, max;       // x10
    int16_t sr;             // średnia x100
    uint8_t m_min, m_max, n;  // n = 0: brak pomiarów
  } p[GODZIN];
};

// v0.52: odcinki po 6 godzin (UTC) z 31 dni; minuty min/max podzielone przez 2, n = liczba próbek / 6
struct Miesiac {
  static const int ILE = 124;
  uint32_t ost;  // najnowszy odcinek (czas / 21600); starsze niż ost - 123 nie istnieją
  Zwarte::Pol p[ILE];
};

struct Wynik {
  bool t_ok = false, h_ok = false;
  float tmin = 0, tmax = 0, tavg = 0, hmin = 0, hmax = 0, havg = 0;
  time_t kiedy_tmin = 0, kiedy_tmax = 0, kiedy_hmin = 0, kiedy_hmax = 0;
  time_t od = 0;  // najstarszy pomiar w okresie
};

// v0.95: max i min od ostatniego resetu na ekranie (osobno temperatura i wilgotność), z datą i godziną.
// Zapis we flashu razem z historią, raz na godzinę, i od razu po resecie.
class Rekordy {
 public:
  struct Wpis {
    int16_t w[4];    // x10: max i min temperatury, max i min wilgotności
    uint32_t k[4];   // kiedy; 0 = jeszcze nic
    uint32_t od[2];  // od kiedy liczone: temperatura, wilgotność; 0 = nigdy nie liczone
  };
  Wpis r[CZUJNIKI] = {};
  void init() {
    nvs_handle_t h;
    size_t n = sizeof(r);
    if (pamiec.otworz("pogoda_hist", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "rekordy", r, &n) != ESP_OK || n != sizeof(r)) memset(r, 0, sizeof(r));
    nvs_close(h);
  }
  void zapisz() {
    nvs_handle_t h;
    if (!zmiana_ || pamiec.otworz("pogoda_hist", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "rekordy", r, sizeof(r)) == ESP_OK && nvs_commit(h) == ESP_OK) zmiana_ = false;
    nvs_close(h);
  }
  bool nowy(int s) const { return !r[s].od[0]; }
  // pierwszy raz: to, co pamięta historia z 7 dni
  void zasiej(int s, const Wynik &w, time_t teraz) {
    Wpis &x = r[s];
    x = {};
    x.od[0] = x.od[1] = w.od ? w.od : teraz;
    if (w.t_ok) wpisz_(x, 0, w.tmax, w.kiedy_tmax), wpisz_(x, 1, w.tmin, w.kiedy_tmin);
    if (w.h_ok) wpisz_(x, 2, w.hmax, w.kiedy_hmax), wpisz_(x, 3, w.hmin, w.kiedy_hmin);
  }
  void dodaj(int s, float t, float h, time_t teraz) {
    for (int i = 0; i < 4; i++) {
      const float v = i < 2 ? t : h;
      Wpis &x = r[s];
      if (std::isnan(v)) continue;
      const int n = (int) lroundf(v * 10);
      if (!x.k[i] || (i % 2 ? n < x.w[i] : n > x.w[i])) wpisz_(x, i, v, teraz);
    }
  }
  // od teraz, zaczynając od bieżącego odczytu
  void kasuj(int s, bool wilg, float t, float h, time_t teraz) {
    Wpis &x = r[s];
    x.od[wilg] = teraz;
    x.k[wilg * 2] = x.k[wilg * 2 + 1] = 0;
    dodaj(s, t, h, teraz);
    zmiana_ = true;
    zapisz();
  }
  void wyczysc() {
    memset(r, 0, sizeof(r));
    zmiana_ = true;
  }

 private:
  void wpisz_(Wpis &x, int i, float v, time_t kiedy) {
    x.w[i] = (int16_t) lroundf(v * 10);
    x.k[i] = (uint32_t) kiedy;
    zmiana_ = true;
  }
  bool zmiana_ = false;
};
inline Rekordy rekordy;

// Zakres godzin: [start, start+godzin) na wykresie, statystyki z [start, koniec)
struct Zakres {
  uint32_t start = 0;
  int godzin = 24;
  uint32_t koniec = 0;
  int punkty = 24;
};

// numer godziny (czas/3600) lokalnej północy dnia, w którym jest t
inline uint32_t godz_polnocy(time_t t) {
  struct tm a;
  localtime_r(&t, &a);
  a.tm_hour = 0;
  a.tm_min = 0;
  a.tm_sec = 0;
  a.tm_isdst = -1;
  return (uint32_t) (z_lokalnego(a) / 3600);
}

inline Zakres zakres(int okres, time_t teraz) {
  Zakres z;
  uint32_t gn = teraz / 3600;
  uint32_t p = godz_polnocy(teraz);
  switch (okres) {
    case 0: {  // dziś: cały dzień na wykresie, statystyki do teraz
      uint32_t jutro = godz_polnocy((time_t) (p + 26) * 3600);
      z.start = p;
      z.godzin = std::max<int>(1, jutro - p);
      z.koniec = gn + 1;
      z.punkty = z.godzin;
      break;
    }
    case 1: {  // wczoraj
      uint32_t wcz = godz_polnocy((time_t) p * 3600 - 1);
      z.start = wcz;
      z.godzin = std::max<int>(1, p - wcz);
      z.koniec = p;
      z.punkty = z.godzin;
      break;
    }
    case 2: z.start = gn - 23; z.godzin = 24; z.koniec = gn + 1; z.punkty = 24; break;
    case 3: z.start = gn - 71; z.godzin = 72; z.koniec = gn + 1; z.punkty = 72; break;
    case 5: z.start = (gn / 6 + 1) * 6 - 720; z.godzin = 720; z.koniec = gn + 1; z.punkty = 120; break;
    default: z.start = gn - 167; z.godzin = 168; z.koniec = gn + 1; z.punkty = 84; break;
  }
  return z;
}

class Historia {
 public:
  void init() {
    if (gotowe_) return;
    rekordy.init();
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_hist", NVS_READONLY, &h) == ESP_OK) {
      for (int s = 0; s < CZUJNIKI; s++) wczytaj_(h, s, s);
      nvs_close(h);
    }
    // stary podział pamięci: historia zapisana wcześniej w małym NVS przechodzi do osobnej partycji
    if (pamiec.osobna() && nvs_open("pogoda_hist", NVS_READWRITE, &h) == ESP_OK) {
      for (int s = 0; s < CZUJNIKI; s++)
        if (!jest_(s) && wczytaj_(h, s, s)) zmiany_ = true;
      gotowe_ = true;
      zapisz();
      if (!zmiany_) {  // zapis się udał - zwalniamy miejsce na ustawienia
        nvs_erase_all(h);
        nvs_commit(h);
      }
      nvs_close(h);
    }
    // historia z dawnego programu Rybki (0 = DHT, 1..4 = DS1..DS4) - przejęcie jednorazowe
    if (nvs_open("rybki_hist", NVS_READONLY, &h) == ESP_OK) {
      bool przejeto = false;
      for (int i = 0; i < 5; i++) {
        int s = i == 0 ? 0 : DS_PIERWSZY + i - 1;
        if (!jest_(s) && wczytaj_(h, i, s)) przejeto = true;
      }
      nvs_close(h);
      if (przejeto) {
        gotowe_ = zmiany_ = true;
        zapisz();
        ESP_LOGI(TAG_H, "Przejeto historie z programu Rybki");
      }
    }
    gotowe_ = true;
    for (int s = 0; s < CZUJNIKI; s++)
      if (inny_zapis_[s]) zmiany_ = true;  // przy najbliższym zapisie w wybranej postaci
    // v0.43: gdy wszystko jest bezpiecznie we flashu, RAM do zwrotu; nieudany zapis = historia zostaje w RAM
    if (!oszcz.ma(O_HISTORIA)) return;
    zapisz();
    for (int s = 0; s < CZUJNIKI && !zmiany_; s++) do_flasha_(s);
  }

  void zwolnij_teraz() const { zwolnij_wszystko_(); }  // przed aktualizacją
  // zwalnia historię wczytaną na chwilę, gdy nikt o nią nie pyta
  void zwolnij_nieuzywane() const {
    for (auto &k : kesz_)
      if (k.z && esphome::millis() - k.ms > 3000) zwolnij_(k);
  }

  bool gotowe() const { return gotowe_; }

  // ile godzin z pomiarami temperatury jest w pamięci (do kontroli w logu)
  int ile_godzin(int s) const {
    int n = 0;
    if (!jest_(s)) return 0;
    const uint32_t ost = ostatnia_(s);
    if (fl_[s]) {  // bez czytania flasha
      for (uint32_t g = ost < GODZIN ? 1 : ost - GODZIN + 1; g <= ost; g++)
        n += biez_[s].godzina == g ? biez_[s].n_t > 0 : zal_[s].godzina == g ? zal_[s].n_t > 0 : g <= ost_[s] && ost_[s] - g < (uint32_t) GODZIN && (sa_[s][g % GODZIN / 8] >> (g % 8) & 1);
      return n;
    }
    for (uint32_t g = ost < GODZIN ? 0 : ost - GODZIN + 1; g <= ost; g++) n += wez_(s, g).n_t > 0;
    return n;
  }

  void dodaj(int s, float t, float h, time_t teraz) {
    if (!gotowe_ || s < 0 || s >= CZUJNIKI) return;
    uint32_t g = teraz / 3600;
    zwolnij_nieuzywane();
    if (ostatnia_godz_ != 0 && g != ostatnia_godz_) {  // minęła pełna godzina
      zapisz();
      for (auto &d : dzis_) d.od = 0;
      for (auto &d : doba_) d.od = 0;
    }
    ostatnia_godz_ = g;
    if (std::isnan(t) && std::isnan(h)) return;
    if (!przydziel_(s)) return;
    Kubel k = wez_(s, g);
    k.godzina = g;
    uint8_t m = (teraz % 3600) / 60;
    if (!std::isnan(t)) {
      int16_t v = (int16_t) lroundf(t * 10);
      if (k.n_t == 0 || v < k.tmin) { k.tmin = v; k.m_tmin = m; }
      if (k.n_t == 0 || v > k.tmax) { k.tmax = v; k.m_tmax = m; }
      k.tsum += v;
      k.n_t++;
    }
    if (!std::isnan(h)) {
      int16_t v = (int16_t) lroundf(h * 10);
      if (k.n_h == 0 || v < k.hmin) { k.hmin = v; k.m_hmin = m; }
      if (k.n_h == 0 || v > k.hmax) { k.hmax = v; k.m_hmax = m; }
      k.hsum += v;
      k.n_h++;
    }
    wpisz_(s, k);
    zmiany_ = true;
    if (rekordy.nowy(s)) rekordy.zasiej(s, zapytaj(s, g - GODZIN + 1, g + 1), teraz);
    else rekordy.dodaj(s, t, h, teraz);
  }

  void zapisz() {
    if (gotowe_) rekordy.zapisz();
    if (!gotowe_ || !zmiany_) return;
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_hist", NVS_READWRITE, &h) != ESP_OK) return;
    esp_err_t blad = ESP_OK;
    for (int s = 0; s < CZUJNIKI; s++) {
      if (!jest_(s)) continue;
      if (fl_[s]) {
        if (!dopisz_(h, s)) blad = ESP_FAIL;
        continue;
      }
      esp_err_t e = ESP_OK;
      if (dane_[s]) e = nvs_set_blob(h, klucz_('h', s).k, dane_[s], GODZIN * sizeof(Kubel));
      if (t_[s]) e = nvs_set_blob(h, klucz_('t', s).k, t_[s], sizeof(Zwarte));
      if (e == ESP_OK && w_[s]) e = nvs_set_blob(h, klucz_('w', s).k, w_[s], sizeof(Zwarte));
      if (e != ESP_OK) {
        blad = e;
      } else if (inny_zapis_[s]) {  // dopiero gdy nowa postać jest zapisana
        if (dane_[s]) nvs_erase_key(h, klucz_('t', s).k), nvs_erase_key(h, klucz_('w', s).k);
        else nvs_erase_key(h, klucz_('h', s).k);
        inny_zapis_[s] = false;
      }
    }
    nvs_commit(h);
    nvs_close(h);
    if (blad != ESP_OK) {
      ESP_LOGW(TAG_H, "Historia nie zapisana: %s", esp_err_to_name(blad));
      return;
    }
    zmiany_ = false;
    ESP_LOGI(TAG_H, "Zapisano historie do pamieci flash");
  }

  // Kasuje całą historię (pamięć i flash)
  void wyczysc() {
    if (!gotowe_) return;
    nvs_handle_t h;
    const bool ok = pamiec.otworz("pogoda_hist", NVS_READWRITE, &h) == ESP_OK;
    for (int s = 0; s < CZUJNIKI; s++) {
      if (fl_[s] && ok) nvs_erase_key(h, klucz_('t', s).k), nvs_erase_key(h, klucz_('w', s).k);
      if (ok) nvs_erase_key(h, klucz_('T', s).k), nvs_erase_key(h, klucz_('W', s).k);
      zwin_ost_[s][0] = zwin_ost_[s][1] = 0;
      wyzeruj_(s);
    }
    if (ok) nvs_commit(h), nvs_close(h);
    rekordy.wyczysc();
    zmiany_ = true;
    zapisz();
  }

  // Statystyki z godzin [start, koniec)
  Wynik zapytaj(int s, uint32_t start, uint32_t koniec) const {
    if (!gotowe_ || s < 0 || s >= CZUJNIKI || !jest_(s)) return {};
    Suma x;
    if (koniec - start > (uint32_t) GODZIN) {
      const uint32_t od = koniec - GODZIN;
      const uint32_t p = (od / 6 + 1) * 6;  // od tej godziny liczą się dokładne, wcześniej odcinki
      bool ma = false;
      if (auto *m = (Miesiac *) malloc(sizeof(Miesiac))) {
        for (char co : {'T', 'W'})
          if (miesiac_(s, co, *m)) {
            for (uint32_t b = start / 6; b * 6 < p; b++) dolicz_odcinek_(x, *m, b, co);
            ma = true;
          }
        free(m);
      }
      start = ma ? p : od;
    }
    for (uint32_t g = start; g < koniec; g++) dolicz_(x, wez_(s, g), g);
    return wynik_(x);
  }

  // Dziś od północy. Pytają o to ekrany i role co chwilę, więc minione godziny są policzone raz.
  Wynik dzis(int s, time_t teraz) const { return od_godziny_(dzis_, s, godz_polnocy(teraz), teraz); }
  // v0.95: ostatnie 24 godziny (bieżąca i 23 poprzednie), jak okres "24h" na wykresie
  Wynik doba(int s, time_t teraz) const { return od_godziny_(doba_, s, teraz / 3600 - 23, teraz); }

  // Serie min/max wykresu (wartości x10); zwraca false, gdy brak danych
  bool wykres(int s, const Zakres &z, bool wilg, int32_t *mins, int32_t *maxs, int32_t &lo, int32_t &hi) const {
    bool jest = false;
    int na_punkt = std::max(1, z.godzin / z.punkty);
    Miesiac *m = nullptr;
    const uint32_t dokladne = z.koniec > (uint32_t) GODZIN ? z.koniec - GODZIN : 0;
    if (z.godzin > GODZIN && jest_(s) && (m = (Miesiac *) malloc(sizeof(Miesiac))) && !miesiac_(s, wilg ? 'W' : 'T', *m)) free(m), m = nullptr;
    for (int p = 0; p < z.punkty; p++) {
      int32_t mn = INT32_MAX, mx = INT32_MIN;
      for (int j = 0; j < na_punkt; j++) {
        if (!jest_(s)) break;
        uint32_t g = z.start + p * na_punkt + j;
        const Kubel k = wez_(s, g);
        if (k.godzina != g) continue;
        if (!wilg && k.n_t) { mn = std::min<int32_t>(mn, k.tmin); mx = std::max<int32_t>(mx, k.tmax); }
        if (wilg && k.n_h) { mn = std::min<int32_t>(mn, k.hmin); mx = std::max<int32_t>(mx, k.hmax); }
      }
      if (m && z.start + p * na_punkt < dokladne)
        if (const auto *o = odcinek_(*m, (z.start + p * na_punkt) / 6)) mn = std::min<int32_t>(mn, o->min), mx = std::max<int32_t>(mx, o->max);
      if (mn == INT32_MAX) {
        mins[p] = maxs[p] = LV_CHART_POINT_NONE;
      } else {
        mins[p] = mn;
        maxs[p] = mx;
        if (!jest) { lo = mn; hi = mx; }
        lo = std::min(lo, mn);
        hi = std::max(hi, mx);
        jest = true;
      }
    }
    free(m);
    return jest;
  }

 private:
  struct Suma {
    int32_t ts = 0, hs = 0;
    uint32_t tn = 0, hn = 0;
    int16_t tmin = 0, tmax = 0, hmin = 0, hmax = 0;
    uint32_t k_tmin = 0, k_tmax = 0, k_hmin = 0, k_hmax = 0;  // kiedy
    uint32_t od = 0;
  };
  static void dolicz_(Suma &x, const Kubel &k, uint32_t g) {
    if (k.godzina != g || !(k.n_t || k.n_h)) return;
    const uint32_t baza = g * 3600;
    if (k.n_t) {
      if (!x.tn || k.tmin < x.tmin) x.tmin = k.tmin, x.k_tmin = baza + k.m_tmin * 60;
      if (!x.tn || k.tmax > x.tmax) x.tmax = k.tmax, x.k_tmax = baza + k.m_tmax * 60;
      x.ts += k.tsum;
      x.tn += k.n_t;
    }
    if (k.n_h) {
      if (!x.hn || k.hmin < x.hmin) x.hmin = k.hmin, x.k_hmin = baza + k.m_hmin * 60;
      if (!x.hn || k.hmax > x.hmax) x.hmax = k.hmax, x.k_hmax = baza + k.m_hmax * 60;
      x.hs += k.hsum;
      x.hn += k.n_h;
    }
    if (!x.od) x.od = baza;
  }
  static Wynik wynik_(const Suma &x) {
    Wynik w;
    w.od = x.od;
    if ((w.t_ok = x.tn)) {
      w.tmin = x.tmin / 10.0f, w.tmax = x.tmax / 10.0f, w.tavg = x.ts / 10.0f / x.tn;
      w.kiedy_tmin = x.k_tmin, w.kiedy_tmax = x.k_tmax;
    }
    if ((w.h_ok = x.hn)) {
      w.hmin = x.hmin / 10.0f, w.hmax = x.hmax / 10.0f, w.havg = x.hs / 10.0f / x.hn;
      w.kiedy_hmin = x.k_hmin, w.kiedy_hmax = x.k_hmax;
    }
    return w;
  }

  struct Dzis {
    uint32_t od = 0, do_g = 0;  // policzone godziny [od, do_g)
    Suma x;
  };
  // pam = policzone wcześniej pełne godziny od chwili 'od'
  Wynik od_godziny_(Dzis *pam, int s, uint32_t od, time_t teraz) const {
    const uint32_t g = teraz / 3600;
    if (!gotowe_ || s < 0 || s >= CZUJNIKI || !fl_[s]) return zapytaj(s, od, g + 1);
    Dzis &d = pam[s];
    if (d.od != od || d.do_g != g) {
      d = {};
      brak_ram_ = false;
      for (uint32_t i = od; i < g; i++) dolicz_(d.x, wez_(s, i), i);
      if (!brak_ram_) d.od = od, d.do_g = g;  // inaczej policzy następnym razem
    }
    Suma x = d.x;
    dolicz_(x, wez_(s, g), g);
    return wynik_(x);
  }

  // ---- v0.43: historia we flashu ----
  struct Kesz {
    Zwarte *z;
    int8_t s;
    char co;
    uint32_t ms;
  };
  static void zwolnij_(Kesz &k) {
    free(k.z);
    k.z = nullptr;
  }
  void zwolnij_wszystko_() const {
    for (auto &k : kesz_) zwolnij_(k);
  }
  // 7 dni jednej wielkości: z RAM albo wczytane na chwilę z flasha. Wskaźnik jest ważny do następnego wołania.
  Zwarte *zw_(int s, char co) const {
    if (!fl_[s]) return co == 't' ? t_[s] : w_[s];
    if (!(co == 't' ? ma_t_[s] : ma_w_[s])) return nullptr;
    Kesz *cel = &kesz_[0];
    for (auto &k : kesz_) {
      if (k.z && k.s == s && k.co == co) {
        k.ms = esphome::millis();
        return k.z;
      }
      if (cel->z && (!k.z || (int32_t) (cel->ms - k.ms) > 0)) cel = &k;  // wolne albo najdawniej używane
    }
    if (!cel->z) cel->z = (Zwarte *) malloc(sizeof(Zwarte));
    nvs_handle_t h;
    bool ok = false;
    if (cel->z && pamiec.otworz("pogoda_hist", NVS_READONLY, &h) == ESP_OK) {
      ok = blob_(h, klucz_(co, s), cel->z, sizeof(Zwarte));
      nvs_close(h);
    }
    if (!ok) {
      zwolnij_(*cel);
      brak_ram_ = true;
      return nullptr;
    }
    cel->s = s, cel->co = co, cel->ms = esphome::millis();
    return cel->z;
  }
  // historia czujnika jest już we flashu: w RAM zostaje ostatnia godzina
  void do_flasha_(int s) {
    if (!t_[s]) return;
    const uint32_t ost = ostatnia_(s);
    const Kubel k = wez_(s, ost);
    zaznacz_(s, *t_[s]);
    ma_t_[s] = true;
    ma_w_[s] = w_[s] != nullptr;
    free(t_[s]), free(w_[s]);
    t_[s] = w_[s] = nullptr;
    fl_[s] = true;
    biez_[s] = k, ost_[s] = ost;
  }
  void zaznacz_(int s, const Zwarte &z) {
    memset(sa_[s], 0, sizeof(sa_[s]));
    for (int i = 0; i < GODZIN; i++)
      if (z.p[i].n) sa_[s][i / 8] |= 1 << (i % 8);
  }
  // dopisuje do flasha bieżącą godzinę (i poprzednią, jeśli jej zapis się nie udał)
  bool dopisz_(nvs_handle_t h, int s) {
    if (!brudna_[s]) return true;
    bool ok = true;
    for (char co : {'t', 'w'}) {
      const bool jest = co == 't' ? biez_[s].n_t || zal_[s].n_t : biez_[s].n_h || zal_[s].n_h;
      if (!jest) continue;
      bool &ma = co == 't' ? ma_t_[s] : ma_w_[s];
      zwolnij_wszystko_();  // jeden blok naraz
      Zwarte *z = ma ? zw_(s, co) : (Zwarte *) calloc(1, sizeof(Zwarte));
      if (!z) {
        ok = false;
        continue;
      }
      for (const Kubel *k : {&zal_[s], &biez_[s]}) {
        if (co == 't' && k->n_t) wpisz_pole_(*z, k->godzina, k->tmin, k->tmax, k->tsum, k->n_t, k->m_tmin, k->m_tmax);
        if (co == 'w' && k->n_h) wpisz_pole_(*z, k->godzina, k->hmin, k->hmax, k->hsum, k->n_h, k->m_hmin, k->m_hmax);
      }
      const bool zapisane = nvs_set_blob(h, klucz_(co, s).k, z, sizeof(Zwarte)) == ESP_OK;
      if (zapisane) {
        if (co == 't') zaznacz_(s, *z);
        zwin_(h, s, co, *z);
        ost_[s] = z->ost > ost_[s] || ost_[s] - z->ost >= (uint32_t) GODZIN ? z->ost : ost_[s];
      }
      ok &= zapisane;
      if (!ma) free(z), ma = zapisane;
      zwolnij_wszystko_();
    }
    if (ok) brudna_[s] = false, zal_[s] = {};
    return ok;
  }

  // ---- v0.52: 30 dni w odcinkach po 6 godzin ----
  static const Zwarte::Pol *odcinek_(const Miesiac &m, uint32_t b) {
    return b <= m.ost && m.ost - b < (uint32_t) Miesiac::ILE && m.p[b % Miesiac::ILE].n ? &m.p[b % Miesiac::ILE] : nullptr;
  }
  static bool miesiac_(int s, char co, Miesiac &m) {
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_hist", NVS_READONLY, &h) != ESP_OK) return false;
    const bool ok = blob_(h, klucz_(co, s), &m, sizeof(m));
    nvs_close(h);
    return ok;
  }
  static void dolicz_odcinek_(Suma &x, const Miesiac &m, uint32_t b, char co) {
    const auto *p = odcinek_(m, b);
    if (!p) return;
    const uint32_t baza = b * 21600, n = p->n * 6;
    const int32_t suma = lroundf(p->sr * (float) n / 10);
    if (co == 'T') {
      if (!x.tn || p->min < x.tmin) x.tmin = p->min, x.k_tmin = baza + p->m_min * 120;
      if (!x.tn || p->max > x.tmax) x.tmax = p->max, x.k_tmax = baza + p->m_max * 120;
      x.ts += suma, x.tn += n;
    } else {
      if (!x.hn || p->min < x.hmin) x.hmin = p->min, x.k_hmin = baza + p->m_min * 120;
      if (!x.hn || p->max > x.hmax) x.hmax = p->max, x.k_hmax = baza + p->m_max * 120;
      x.hs += suma, x.hn += n;
    }
    if (!x.od || baza < x.od) x.od = baza;
  }
  // Zamknięte odcinki z zapisu godzinowego przechodzą do miesięcznego (za pierwszym razem całe 7 dni).
  void zwin_(nvs_handle_t h, int s, char co, const Zwarte &z) {
    const uint32_t teraz = z.ost / 6;
    uint32_t &ost = zwin_ost_[s][co == 'w'];
    if (!teraz || ost == teraz - 1 || pamiec.ciasno()) return;
    auto *m = (Miesiac *) malloc(sizeof(Miesiac));
    if (!m) return;  // następnym razem
    const Klucz k = klucz_(co - 32, s);
    // zegar cofnięty o ponad tydzień: od nowa
    if (!blob_(h, k, m, sizeof(*m)) || (m->ost >= teraz && m->ost - teraz > 28)) memset(m, 0, sizeof(*m));
    bool nowe = false;
    for (uint32_t b = std::max(m->ost + 1, teraz > 28 ? teraz - 28 : 0); b < teraz; b++) {
      if (b - m->ost >= (uint32_t) Miesiac::ILE) memset(m->p, 0, sizeof(m->p));
      else for (uint32_t i = m->ost + 1; i <= b; i++) m->p[i % Miesiac::ILE] = {};
      m->ost = b;
      nowe = true;
      Zwarte::Pol o = {};
      float suma = 0;
      uint32_t n = 0;
      for (int j = 0; j < 6; j++) {
        const auto *p = pole_(&z, b * 6 + j);
        if (!p) continue;
        if (!n || p->min < o.min) o.min = p->min, o.m_min = (j * 60 + p->m_min) / 2;
        if (!n || p->max > o.max) o.max = p->max, o.m_max = (j * 60 + p->m_max) / 2;
        suma += (float) p->sr * p->n;
        n += p->n;
      }
      if (n) o.sr = lroundf(suma / n), o.n = std::max<uint32_t>(1, n / 6), m->p[b % Miesiac::ILE] = o;
    }
    if (!nowe || nvs_set_blob(h, k.k, m, sizeof(*m)) == ESP_OK) ost = teraz - 1;
    free(m);
  }

  struct Klucz { char k[4]; };
  static Klucz klucz_(char c, int nr) { return {{c, char('0' + nr), 0, 0}}; }
  bool jest_(int s) const { return dane_[s] || t_[s] || fl_[s]; }
  void wyzeruj_(int s) {
    if (dane_[s]) memset(dane_[s], 0, GODZIN * sizeof(Kubel));
    if (t_[s]) memset(t_[s], 0, sizeof(Zwarte));
    if (w_[s]) memset(w_[s], 0, sizeof(Zwarte));
    if (fl_[s]) zwolnij_wszystko_(), ma_t_[s] = ma_w_[s] = brudna_[s] = false, ost_[s] = 0, zal_[s] = {}, memset(sa_[s], 0, sizeof(sa_[s]));
    dzis_[s] = doba_[s] = {};
    biez_[s] = {};
  }
  uint32_t ostatnia_(int s) const {
    if (fl_[s]) {  // bieżąca, także gdy zegar cofnięto o ponad tydzień
      const uint32_t b = biez_[s].godzina;
      return b && (b > ost_[s] || ost_[s] - b >= (uint32_t) GODZIN) ? b : ost_[s];
    }
    if (t_[s]) return std::max(t_[s]->ost, w_[s] ? w_[s]->ost : 0);
    uint32_t x = 0;
    for (int g = 0; dane_[s] && g < GODZIN; g++) x = std::max(x, dane_[s][g].godzina);
    return x;
  }

  // jedna godzina, niezależnie od postaci zapisu; brak danych = same zera
  Kubel wez_(int s, uint32_t g) const {
    if (dane_[s]) return dane_[s][g % GODZIN].godzina == g ? dane_[s][g % GODZIN] : Kubel{};
    if (biez_[s].godzina == g && g) return biez_[s];  // bieżąca godzina: dokładne sumy
    if (zal_[s].godzina == g && g) return zal_[s];
    Kubel k{};
    if (fl_[s] && (g > ost_[s] || ostatnia_(s) - g >= (uint32_t) GODZIN)) return k;  // na pewno nie ma: bez czytania flasha
    if (const auto *p = pole_(zw_(s, 't'), g)) {
      k.godzina = g;
      k.tmin = p->min, k.tmax = p->max, k.m_tmin = p->m_min, k.m_tmax = p->m_max, k.n_t = p->n;
      k.tsum = lroundf(p->sr * p->n / 10.0f);
    }
    if (const auto *p = pole_(zw_(s, 'w'), g)) {
      k.godzina = g;
      k.hmin = p->min, k.hmax = p->max, k.m_hmin = p->m_min, k.m_hmax = p->m_max, k.n_h = p->n;
      k.hsum = lroundf(p->sr * p->n / 10.0f);
    }
    return k;
  }
  static const Zwarte::Pol *pole_(const Zwarte *z, uint32_t g) {
    return z && g <= z->ost && z->ost - g < (uint32_t) GODZIN && z->p[g % GODZIN].n ? &z->p[g % GODZIN] : nullptr;
  }
  void wpisz_(int s, const Kubel &k) {
    if (dane_[s]) {
      dane_[s][k.godzina % GODZIN] = k;
      return;
    }
    if (fl_[s]) {
      // poprzednia godzina, której nie udało się zapisać, czeka na następny raz
      if (brudna_[s] && biez_[s].godzina != k.godzina) zal_[s] = biez_[s];
      brudna_[s] = true;
      biez_[s] = k;
      return;
    }
    biez_[s] = k;
    if (k.n_t) wpisz_pole_(*t_[s], k.godzina, k.tmin, k.tmax, k.tsum, k.n_t, k.m_tmin, k.m_tmax);
    if (!k.n_h) return;
    if (!w_[s]) w_[s] = (Zwarte *) calloc(1, sizeof(Zwarte));  // wilgotność tylko tam, gdzie jest
    if (w_[s]) wpisz_pole_(*w_[s], k.godzina, k.hmin, k.hmax, k.hsum, k.n_h, k.m_hmin, k.m_hmax);
  }
  static void wpisz_pole_(Zwarte &z, uint32_t g, int16_t mn, int16_t mx, int32_t suma, uint16_t n, uint8_t m_mn, uint8_t m_mx) {
    if (g > z.ost) {  // miejsca po godzinach bez pomiarów i po tych sprzed tygodnia
      if (g - z.ost >= (uint32_t) GODZIN) memset(z.p, 0, sizeof(z.p));
      else for (uint32_t i = z.ost + 1; i <= g; i++) z.p[i % GODZIN] = {};
      z.ost = g;
    } else if (z.ost - g >= (uint32_t) GODZIN) {  // zegar cofnięty o ponad tydzień
      memset(z.p, 0, sizeof(z.p));
      z.ost = g;
    }
    z.p[g % GODZIN] = {mn, mx, (int16_t) lroundf(suma * 10.0f / n), m_mn, m_mx, (uint8_t) std::min<int>(n, 255)};
  }

  // tylko dla czujników, które naprawdę coś zmierzyły
  bool przydziel_(int s) {
    if (jest_(s)) return true;
    if (oszcz.ma(O_HISTORIA) && gotowe_) return fl_[s] = true;  // nowy czujnik: pierwszy zapis po godzinie
    if (oszcz.ma(O_HISTORIA)) t_[s] = (Zwarte *) calloc(1, sizeof(Zwarte));
    else dane_[s] = (Kubel *) calloc(GODZIN, sizeof(Kubel));
    if (!jest_(s)) ESP_LOGE(TAG_H, "Brak pamieci na historie czujnika %d", s);
    return jest_(s);
  }
  static bool blob_(nvs_handle_t h, const Klucz &k, void *cel, size_t ile) {
    size_t rozm = 0;
    if (nvs_get_blob(h, k.k, nullptr, &rozm) != ESP_OK || rozm != ile) return false;
    return !cel || nvs_get_blob(h, k.k, cel, &rozm) == ESP_OK;
  }
  // Postać zapisu z flasha może być inna niż wybrana w ustawieniach. Gdy są obie (np. moduł wrócił na chwilę
  // do starszego programu, który zna tylko pełną), godziny się uzupełniają, a wygrywa nowsza.
  bool wczytaj_(nvs_handle_t h, int nr_klucza, int s) {
    const bool pelna = blob_(h, klucz_('h', nr_klucza), nullptr, GODZIN * sizeof(Kubel));
    const bool zwarta = blob_(h, klucz_('t', nr_klucza), nullptr, sizeof(Zwarte));
    const bool wilg = blob_(h, klucz_('w', nr_klucza), nullptr, sizeof(Zwarte));
    if ((!pelna && !zwarta && !wilg) || !przydziel_(s)) return false;
    bool jest = false;
    if (zwarta || wilg) {
      if (t_[s]) {
        if (zwarta && !blob_(h, klucz_('t', nr_klucza), t_[s], sizeof(Zwarte))) memset(t_[s], 0, sizeof(Zwarte));
        else jest |= zwarta;
        if (wilg && (w_[s] = (Zwarte *) calloc(1, sizeof(Zwarte)))) {
          if (!blob_(h, klucz_('w', nr_klucza), w_[s], sizeof(Zwarte))) memset(w_[s], 0, sizeof(Zwarte));
          else jest = true;
        }
      } else if (auto *z = (Zwarte *) malloc(sizeof(Zwarte))) {
        for (int co = 0; co < 2; co++) {
          if (!blob_(h, klucz_(co ? 'w' : 't', nr_klucza), z, sizeof(Zwarte))) continue;
          for (uint32_t g = z->ost < GODZIN ? 1 : z->ost - GODZIN + 1; g <= z->ost; g++) {
            const auto *p = pole_(z, g);
            if (!p) continue;
            Kubel k = wez_(s, g);
            k.godzina = g;
            const int32_t suma = lroundf(p->sr * p->n / 10.0f);
            if (co) k.hmin = p->min, k.hmax = p->max, k.hsum = suma, k.n_h = p->n, k.m_hmin = p->m_min, k.m_hmax = p->m_max;
            else k.tmin = p->min, k.tmax = p->max, k.tsum = suma, k.n_t = p->n, k.m_tmin = p->m_min, k.m_tmax = p->m_max;
            wpisz_(s, k);
          }
          jest = true;
        }
        free(z);
      }
    }
    if (pelna) {
      if (dane_[s] && !jest) {
        jest = blob_(h, klucz_('h', nr_klucza), dane_[s], GODZIN * sizeof(Kubel));
        if (!jest) memset(dane_[s], 0, GODZIN * sizeof(Kubel));
      } else if (auto *k = (Kubel *) malloc(GODZIN * sizeof(Kubel))) {  // raz: przejście na drugą postać
        if (blob_(h, klucz_('h', nr_klucza), k, GODZIN * sizeof(Kubel))) {
          const uint32_t mam = ostatnia_(s);
          uint32_t nowa = 0;
          for (int i = 0; i < GODZIN; i++) nowa = std::max(nowa, k[i].godzina);
          for (uint32_t g = nowa < GODZIN ? 1 : nowa - GODZIN + 1; g <= nowa; g++)
            if (k[g % GODZIN].godzina == g && (g >= mam || !wez_(s, g).godzina) && !(mam > g && mam - g >= (uint32_t) GODZIN)) {
              wpisz_(s, k[g % GODZIN]);
              jest = true;
            }
        }
        free(k);
      } else {
        ESP_LOGW(TAG_H, "Brak pamieci na przejecie historii czujnika %d", s);
        return jest;  // stary zapis zostaje we flashu
      }
    }
    inny_zapis_[s] = dane_[s] ? zwarta || wilg : pelna;
    // dawne fałszywe odczyty 85,0 z DS18B20: maksimum godziny zastępuje średnia
    const uint32_t ost = ostatnia_(s);
    for (uint32_t g = ost < GODZIN ? 1 : ost - GODZIN + 1; s >= DS_PIERWSZY && g <= ost; g++) {
      Kubel k = wez_(s, g);
      if (k.n_t > 1 && k.tmax == 850 && k.tmin < 600) {
        k.tsum -= 850;
        k.n_t--;
        k.tmax = (int16_t) std::max<int32_t>(k.tmin, lroundf((float) k.tsum / k.n_t));
        wpisz_(s, k);
      }
    }
    if (jest) ESP_LOGI(TAG_H, "Wczytano historie: %s", NAZWY[s]);
    return jest;
  }
  Zwarte *t_[CZUJNIKI] = {}, *w_[CZUJNIKI] = {};  // postać zwarta: temperatura, wilgotność
  Kubel biez_[CZUJNIKI] = {};                     // i jej bieżąca godzina
  bool inny_zapis_[CZUJNIKI] = {};                // we flashu jest też druga postać - do skasowania po zapisie
  Kubel *dane_[CZUJNIKI] = {};
  // historia we flashu: co tam jest, ostatnia godzina, liczba godzin; bieżąca czeka w biez_, niezapisana wcześniejsza w zal_
  bool fl_[CZUJNIKI] = {}, ma_t_[CZUJNIKI] = {}, ma_w_[CZUJNIKI] = {}, brudna_[CZUJNIKI] = {};
  uint32_t ost_[CZUJNIKI] = {};
  uint8_t sa_[CZUJNIKI][GODZIN / 8] = {};  // które godziny mają temperaturę
  Kubel zal_[CZUJNIKI] = {};
  uint32_t zwin_ost_[CZUJNIKI][2] = {};    // ostatni odcinek w zapisie miesięcznym
  mutable Dzis dzis_[CZUJNIKI], doba_[CZUJNIKI];
  mutable Kesz kesz_[4] = {};  // dwa czujniki DHT albo cztery DS18B20 na jednym wykresie
  mutable bool brak_ram_ = false;
  bool gotowe_ = false;
  bool zmiany_ = false;
  uint32_t ostatnia_godz_ = 0;
};

inline Historia historia;

#ifndef BEZ_EKRANU
// ---------------------------------------------------------------------
//  Ekran szczegółów (320x240 poziomo): wykres po lewej, tabela po prawej
// ---------------------------------------------------------------------
struct Szczegoly {
  int czujnik = 0;
  int okres = 0;      // indeks w OKRESY_TXT; OKRESOW = max i min od resetu
  bool wilg = false;  // wykres: false = temperatura, true = wilgotność
  lv_obj_t *chart = nullptr, *tytul = nullptr;
  lv_chart_series_t *s_max = nullptr, *s_min = nullptr;
  lv_obj_t *os_gora = nullptr, *os_dol = nullptr, *opis = nullptr;
  lv_obj_t *tab[6][3] = {};
  // karty "od resetu" na miejscu wykresu i tabeli
  lv_obj_t *reset = nullptr, *rek[4][2] = {}, *kasuj[2] = {}, *info = nullptr;
  float t = NAN, h = NAN;
  time_t teraz = 0;
  uint32_t ms = 0, pyt_ms = 0;  // kiedy odświeżone; kiedy padło pytanie przed skasowaniem
  int8_t pyt = -1;
};
inline Szczegoly sz;

// "14:20" (ten sam dzień lub zakres do 24 h) albo "12.11"
inline std::string kiedy_krotko(time_t t, time_t teraz, bool z_godzina) {
  if (t == 0) return "--";
  struct tm a, b;
  localtime_r(&t, &a);
  localtime_r(&teraz, &b);
  char buf[12];
  if (z_godzina || (a.tm_yday == b.tm_yday && a.tm_year == b.tm_year))
    strftime(buf, sizeof(buf), "%H:%M", &a);
  else
    strftime(buf, sizeof(buf), "%d.%m", &a);
  return buf;
}

// "dzis 14:20", "wczoraj 05:40" albo "12.11 14:20"
inline std::string kiedy(time_t t, time_t teraz) {
  struct tm a, b, c;
  localtime_r(&t, &a);
  localtime_r(&teraz, &b);
  time_t wczoraj = teraz - 86400;
  localtime_r(&wczoraj, &c);
  char buf[24];
  const bool dzis = a.tm_yday == b.tm_yday && a.tm_year == b.tm_year, wcz = a.tm_yday == c.tm_yday && a.tm_year == c.tm_year;
  strftime(buf, sizeof(buf), dzis || wcz ? " %H:%M" : "%d.%m %H:%M", &a);
  return dzis ? std::string(TL("dzis")) + buf : wcz ? std::string(TL("wczoraj")) + buf : std::string(buf);
}

inline lv_obj_t *etykieta_(lv_obj_t *rodzic, int x, int y, uint32_t kolor, const lv_font_t *font) {
  lv_obj_t *l = lv_label_create(rodzic);
  lv_obj_set_pos(l, x, y);
  lv_obj_set_style_text_color(l, barwa(kolor), 0);
  lv_obj_set_style_text_font(l, font, 0);
  lv_label_set_text(l, "");
  return l;
}

// Tworzy wykres (w pudełku box_w) i tabelę statystyk (w pudełku box_t)
inline void utworz_szczegoly(lv_obj_t *box_w, lv_obj_t *box_t, const lv_font_t *maly) {
  if (sz.chart) return;
  lv_obj_t *c = lv_chart_create(box_w);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(c, 0, 0);
  lv_obj_set_style_pad_left(c, 30, 0);
  lv_obj_set_style_pad_right(c, 2, 0);
  lv_obj_set_style_pad_top(c, 16, 0);
  lv_obj_set_style_pad_bottom(c, 14, 0);
  lv_obj_set_style_line_color(c, barwa(0x2C3642), LV_PART_MAIN);
  lv_obj_set_style_line_width(c, 2, LV_PART_ITEMS);
  lv_obj_set_style_width(c, 0, LV_PART_INDICATOR);
  lv_obj_set_style_height(c, 0, LV_PART_INDICATOR);
  lv_obj_clear_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_chart_set_type(c, LV_CHART_TYPE_LINE);
  lv_chart_set_div_line_count(c, 5, 5);
  sz.s_max = lv_chart_add_series(c, barwa(0xFF7A59), LV_CHART_AXIS_PRIMARY_Y);
  sz.s_min = lv_chart_add_series(c, barwa(0x4FA3FF), LV_CHART_AXIS_PRIMARY_Y);
  sz.chart = c;
  {  // v0.48: wykres na cały ekran
    lv_obj_t *b = lv_button_create(box_t);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, lv_pct(100), 28);
    lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(b, barwa(0x1E88E5), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_add_event_cb(b, [](lv_event_t *e) { kolaj::duzy.otworz((lv_obj_t *) lv_event_get_user_data(e), sz.tytul); }, LV_EVENT_CLICKED, box_w);
    lv_obj_add_event_cb(b, kolaj::rozwin_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  }
  sz.os_gora = etykieta_(box_w, 0, 14, 0x8A949E, maly);
  sz.os_dol = etykieta_(box_w, 0, 0, 0x8A949E, maly);
  lv_obj_align(sz.os_dol, LV_ALIGN_BOTTOM_LEFT, 0, -10);
  sz.opis = etykieta_(box_w, 0, 0, 0xE0E6EC, maly);
  lv_obj_align(sz.opis, LV_ALIGN_TOP_LEFT, 30, -2);

  // tabela: kolumny opis / temperatura / wilgotność
  static const int X[3] = {0, 30, 80};
  static const int Y[6] = {0, 16, 30, 48, 62, 80};
  for (int r = 0; r < 6; r++)
    for (int k = 0; k < 3; k++) {
      uint32_t kol = (k == 0) ? 0x8A949E : (r == 2 || r == 4) ? 0x8A949E : 0xFFFFFF;
      sz.tab[r][k] = etykieta_(box_t, X[k], Y[r], kol, maly);
    }
  lv_label_set_text(sz.tab[0][1], "Temp.");
  lv_label_set_text(sz.tab[0][2], "Wilg.");
  lv_label_set_text(sz.tab[1][0], "max");
  lv_label_set_text(sz.tab[3][0], "min");
  lv_label_set_text(sz.tab[5][0], "sr.");
}

inline void odswiez_rekordy() {
  if (!sz.reset) return;
  const Rekordy::Wpis &x = rekordy.r[sz.czujnik];
  const bool ds = sz.czujnik >= DS_PIERWSZY;
  for (int i = 0; i < (ds ? 2 : 4); i++) {
    const bool ok = x.k[i] && sz.teraz;
    lv_label_set_text(sz.rek[i][0], ((i % 2 ? LV_SYMBOL_DOWN " " : LV_SYMBOL_UP " ") +
                      (ok ? esphome::str_sprintf(i < 2 ? "%.1f°" : "%.0f%%", x.w[i] / 10.0f) : std::string("--"))).c_str());
    lv_label_set_text(sz.rek[i][1], ok ? kiedy(x.k[i], sz.teraz).c_str() : "");
  }
  if (sz.pyt >= 0 && esphome::millis() - sz.pyt_ms > 6000) sz.pyt = -1;
  for (int k = 0; k < 2; k++) {
    if (!sz.kasuj[k]) continue;
    lv_obj_set_style_bg_color(sz.kasuj[k], barwa(sz.pyt == k ? 0xB23A3A : 0x37474F), 0);
    lv_label_set_text(lv_obj_get_child(sz.kasuj[k], 0), sz.pyt == k ? "Na pewno? Stuknij" : k ? "Kasuj wilgotnosc" : "Kasuj temperature");
  }
  if (!sz.info) return;
  std::string t = sz.teraz && x.od[0] ? TL("Od ") + kiedy(x.od[0], sz.teraz) : std::string("");
  if (!ds && sz.teraz && x.od[1] && x.od[1] != x.od[0]) t += TL(", wilgotnosc od ") + kiedy(x.od[1], sz.teraz);
  lv_label_set_text(sz.info, t.c_str());
}
inline void kasuj_cb_(lv_event_t *e) {
  const int k = (int) (intptr_t) lv_event_get_user_data(e);
  const uint32_t ms = esphome::millis();
  if (!sz.teraz) return;
  if (sz.pyt == k && ms - sz.pyt_ms < 6000) {  // drugie stuknięcie potwierdza
    sz.pyt = -1;
    rekordy.kasuj(sz.czujnik, k, sz.t, sz.h, sz.teraz + (ms - sz.ms) / 1000);
  } else {
    sz.pyt = k;
    sz.pyt_ms = ms;
  }
  odswiez_rekordy();
}
// dwie karty (czujnik DS18B20: jedna) na cały wiersz z wykresem i tabelą
inline void pokaz_rekordy_(bool pokazuj) {
  if (pokazuj == (sz.reset != nullptr) || !sz.chart) return;
  if (!pokazuj) {
    lv_obj_delete(sz.reset);
    sz.reset = sz.kasuj[0] = sz.kasuj[1] = nullptr;
    sz.pyt = -1;
    return;
  }
  const lv_font_t *F12 = &lv_font_montserrat_12;
  lv_obj_t *w = sz.reset = lv_obj_create(lv_obj_get_parent(lv_obj_get_parent(sz.chart)));
  lv_obj_remove_style_all(w);
  lv_obj_add_flag(w, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_remove_flag(w, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(w, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_color(w, barwa(0x0E1217), 0);
  lv_obj_set_style_bg_opa(w, LV_OPA_COVER, 0);
  const int kart = sz.czujnik >= DS_PIERWSZY ? 1 : 2;
  for (int k = 0; k < kart; k++) {
    lv_obj_t *o = lv_obj_create(w);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(o, lv_pct(kart == 1 ? 100 : 49), lv_pct(100));
    lv_obj_align(o, k ? LV_ALIGN_TOP_RIGHT : LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(o, barwa(0x1E2630), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, 8, 0);
    lv_label_set_text(etykieta_(o, 8, 4, 0x8FD3FF, F12), k ? "Wilgotnosc" : "Temperatura");
    for (int j = 0; j < 2; j++) {
      sz.rek[k * 2 + j][0] = etykieta_(o, 8, 20 + j * 44, j ? 0x80C8FF : 0xFF9F80, &lv_font_montserrat_20);
      sz.rek[k * 2 + j][1] = etykieta_(o, 8, 44 + j * 44, 0xC8D0D8, F12);
    }
    lv_obj_t *b = sz.kasuj[k] = lv_button_create(o);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, lv_pct(92), 30);
    lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, -5);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_add_event_cb(b, kasuj_cb_, LV_EVENT_CLICKED, (void *) (intptr_t) k);
    lv_obj_center(etykieta_(b, 0, 0, 0xFFFFFF, F12));
  }
}

// Wykres i tabela istnieją tylko przy otwartym ekranie szczegółów (oszczędność RAM).
inline void usun_szczegoly(lv_obj_t *box_w, lv_obj_t *box_t) {
  pokaz_rekordy_(false);
  if (!sz.chart) return;
  kolaj::duzy.zamknij();
  sz.chart = nullptr;
  sz.s_max = sz.s_min = nullptr;
  sz.os_gora = sz.os_dol = sz.opis = nullptr;
  for (auto &r : sz.tab)
    for (auto &k : r) k = nullptr;
  lv_obj_clean(box_w);
  lv_obj_clean(box_t);
}

inline void odswiez_szczegoly(time_t teraz, bool czas_ok, float t_teraz, float h_teraz, lv_obj_t *tytul,
                              lv_obj_t *teraz_lbl, lv_obj_t *info, lv_obj_t *const *przyciski) {
  sz.tytul = tytul;
  kolaj::duzy.odswiez();
  bool ds = sz.czujnik >= DS_PIERWSZY;  // DS18B20 - tylko temperatura
  if (ds) sz.wilg = false;
  if (!sz.chart) return;
  lv_label_set_text(tytul, NAZWY[sz.czujnik]);
  std::string tn = std::isnan(t_teraz) ? std::string("--.-°C") : esphome::str_sprintf("%.1f°C", t_teraz);
  if (!ds) tn += std::isnan(h_teraz) ? std::string("  --%") : esphome::str_sprintf("  %.0f%%", h_teraz);
  lv_label_set_text(teraz_lbl, tn.c_str());
  for (int i = 0; i <= OKRESOW; i++) {
    if (i == sz.okres) lv_obj_add_state(przyciski[i], LV_STATE_CHECKED);
    else lv_obj_remove_state(przyciski[i], LV_STATE_CHECKED);
  }
  sz.t = t_teraz, sz.h = h_teraz;
  sz.teraz = czas_ok ? teraz : 0;
  sz.ms = esphome::millis();
  sz.info = info;
  pokaz_rekordy_(sz.okres == OKRESOW);
  if (sz.okres == OKRESOW) return odswiez_rekordy();
  lv_label_set_text(sz.tab[0][2], ds ? "" : "Wilg.");
  // nagłówek wybranej kolumny = to, co widać na wykresie
  lv_obj_set_style_text_color(sz.tab[0][1], barwa(sz.wilg ? 0x8A949E : 0xFF9F80), 0);
  lv_obj_set_style_text_color(sz.tab[0][2], barwa(sz.wilg ? 0x80C8FF : 0x8A949E), 0);
  lv_label_set_text(sz.opis, sz.wilg ? "Wilgotnosc %" : "Temperatura °C");

  if (!czas_ok) {
    for (int r = 1; r < 6; r++)
      for (int k = 1; k < 3; k++) lv_label_set_text(sz.tab[r][k], "--");
    lv_label_set_text(info, "Czekam na synchronizacje czasu...");
    return;
  }
  Zakres z = zakres(sz.okres, teraz);
  Wynik w = historia.zapytaj(sz.czujnik, z.start, z.koniec);
  bool z_godz = sz.okres <= 2;  // dla 3, 7 i 30 dni pokazujemy datę
  auto v = [](bool ok, float x, const char *f) { return ok ? esphome::str_sprintf(f, x) : std::string("--"); };
  lv_label_set_text(sz.tab[1][1], v(w.t_ok, w.tmax, "%.1f°").c_str());
  lv_label_set_text(sz.tab[2][1], w.t_ok ? kiedy_krotko(w.kiedy_tmax, teraz, z_godz).c_str() : "");
  lv_label_set_text(sz.tab[3][1], v(w.t_ok, w.tmin, "%.1f°").c_str());
  lv_label_set_text(sz.tab[4][1], w.t_ok ? kiedy_krotko(w.kiedy_tmin, teraz, z_godz).c_str() : "");
  lv_label_set_text(sz.tab[5][1], v(w.t_ok, w.tavg, "%.1f°").c_str());
  lv_label_set_text(sz.tab[1][2], v(w.h_ok, w.hmax, "%.0f%%").c_str());
  lv_label_set_text(sz.tab[2][2], w.h_ok ? kiedy_krotko(w.kiedy_hmax, teraz, z_godz).c_str() : "");
  lv_label_set_text(sz.tab[3][2], v(w.h_ok, w.hmin, "%.0f%%").c_str());
  lv_label_set_text(sz.tab[4][2], w.h_ok ? kiedy_krotko(w.kiedy_hmin, teraz, z_godz).c_str() : "");
  lv_label_set_text(sz.tab[5][2], v(w.h_ok, w.havg, "%.0f%%").c_str());

  if (ds)
    for (int r = 1; r < 6; r++) lv_label_set_text(sz.tab[r][2], "");

  static int32_t mins[125], maxs[125];
  int32_t lo = 0, hi = 0;
  int pkt = std::min(z.punkty, 125);
  z.punkty = pkt;
  bool jest = historia.wykres(sz.czujnik, z, sz.wilg, mins, maxs, lo, hi);
  if (pokaz && (!w.od || teraz - w.od < 86400)) {  // pokaz.h: za mało pomiarów na ciekawy wykres
    pokaz_przyklad = jest = true;
    lo = 1000, hi = 0;
    for (int p = 0; p < pkt; p++) {
      const int32_t s = 212 + (int32_t) lroundf(14 * sinf((p - 6) * 6.2832f * 7 / pkt) + 6 * sinf(p * 0.11f));
      mins[p] = s - 4 - p * 7 % 3, maxs[p] = s + 4 + p * 5 % 4;
      lo = std::min(lo, mins[p]), hi = std::max(hi, maxs[p]);
    }
    static const char *const T[6] = {"", "23.6°", "", "18.9°", "", "21.2°"}, *const W[6] = {"", "54%", "", "38%", "", "46%"};
    for (int r = 1; r < 6; r++) lv_label_set_text(sz.tab[r][1], T[r]), lv_label_set_text(sz.tab[r][2], W[r]);
    lv_label_set_text(teraz_lbl, "21.4°C");
  }
  if (sz.chart) {
    lv_chart_set_point_count(sz.chart, pkt);
    if (!jest) { lo = 0; hi = 10; }
    int32_t zapas = std::max<int32_t>(10, (hi - lo) / 8);
    lo = ((lo - zapas) / 10 - (lo - zapas < 0 ? 1 : 0)) * 10;
    hi = ((hi + zapas) / 10 + 1) * 10;
    lv_chart_set_axis_range(sz.chart, LV_CHART_AXIS_PRIMARY_Y, lo, hi);
    lv_chart_set_series_values(sz.chart, sz.s_max, maxs, pkt);
    lv_chart_set_series_values(sz.chart, sz.s_min, mins, pkt);
    lv_chart_refresh(sz.chart);
    const char *jedn = sz.wilg ? "%" : "°";
    lv_label_set_text(sz.os_gora, esphome::str_sprintf("%d%s", (int) (hi / 10), jedn).c_str());
    lv_label_set_text(sz.os_dol, esphome::str_sprintf("%d%s", (int) (lo / 10), jedn).c_str());
  }
  std::string i = w.od ? TL("Dane od ") + kiedy(w.od, teraz) : std::string(TL("Brak danych w tym okresie"));
  lv_label_set_text(info, i.c_str());
}

#endif  // BEZ_EKRANU
}  // namespace pogoda
