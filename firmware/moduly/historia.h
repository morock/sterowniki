// =====================================================================
//  EspTool Pogodynka - historia pomiarów (min / max / średnia) z 7 dni
//  (na bazie KolajTool v0.15)
//
//  Dla każdego czujnika 168 "kubełków" godzinowych: min, max (z minutą,
//  kiedy wystąpiły), suma i liczba próbek -> średnia. 4,7 KB na czujnik.
//  Płytka nie ma PSRAM, więc RAM jest cenny - dłuższa historia jest w CSV na karcie SD.
//  Do flash (NVS) zapis raz na godzinę i przed restartem.
//
//  Okresy: Dziś (od północy), Wczoraj, 24h, 3 dni, 7 dni.
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <string>
#include "nvs.h"
#include "esphome/core/log.h"
#include "esphome/core/helpers.h"
#include "lvgl.h"
#ifndef BEZ_EKRANU  // KC868-A16 (firmware/czujniki): same obliczenia, bez wykresów LVGL
#include "motywy.h"
#endif
#include "pamiec.h"
#include "pogoda.h"

namespace pogoda {

static const char *const TAG_H = "historia";
static const int GODZIN = 168;  // 7 dni
static const int OKRESOW = 5;
static const char *const OKRESY_TXT[OKRESOW] = {"Dzis", "Wczoraj", "24h", "3d", "7d"};

struct Kubel {
  uint32_t godzina;  // czas/3600; 0 = pusty
  int32_t tsum, hsum;
  int16_t tmin, tmax, hmin, hmax;  // wartości x10
  uint16_t n_t, n_h;
  uint8_t m_tmin, m_tmax, m_hmin, m_hmax;  // minuta wystąpienia
};

struct Wynik {
  bool t_ok = false, h_ok = false;
  float tmin = 0, tmax = 0, tavg = 0, hmin = 0, hmax = 0, havg = 0;
  time_t kiedy_tmin = 0, kiedy_tmax = 0, kiedy_hmin = 0, kiedy_hmax = 0;
  time_t od = 0;  // najstarszy pomiar w okresie
};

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
    default: z.start = gn - 167; z.godzin = 168; z.koniec = gn + 1; z.punkty = 84; break;
  }
  return z;
}

class Historia {
 public:
  void init() {
    if (gotowe_) return;
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_hist", NVS_READONLY, &h) == ESP_OK) {
      for (int s = 0; s < CZUJNIKI; s++) wczytaj_(h, s, s);
      nvs_close(h);
    }
    // stary podział pamięci: historia zapisana wcześniej w małym NVS przechodzi do osobnej partycji
    if (pamiec.osobna() && nvs_open("pogoda_hist", NVS_READWRITE, &h) == ESP_OK) {
      for (int s = 0; s < CZUJNIKI; s++)
        if (!dane_[s] && wczytaj_(h, s, s)) zmiany_ = true;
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
        if (!dane_[s] && wczytaj_(h, i, s)) przejeto = true;
      }
      nvs_close(h);
      if (przejeto) {
        gotowe_ = zmiany_ = true;
        zapisz();
        ESP_LOGI(TAG_H, "Przejeto historie z programu Rybki");
      }
    }
    gotowe_ = true;
  }

  bool gotowe() const { return gotowe_; }

  // ile godzin z pomiarami temperatury jest w pamięci (do kontroli w logu)
  int ile_godzin(int s) const {
    int n = 0;
    for (int g = 0; dane_[s] && g < GODZIN; g++) n += dane_[s][g].n_t > 0;
    return n;
  }

  void dodaj(int s, float t, float h, time_t teraz) {
    if (!gotowe_ || s < 0 || s >= CZUJNIKI) return;
    uint32_t g = teraz / 3600;
    if (ostatnia_godz_ != 0 && g != ostatnia_godz_) zapisz();  // minęła pełna godzina
    ostatnia_godz_ = g;
    if (std::isnan(t) && std::isnan(h)) return;
    if (!przydziel_(s)) return;
    Kubel &k = dane_[s][g % GODZIN];
    if (k.godzina != g) {
      memset(&k, 0, sizeof(k));
      k.godzina = g;
    }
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
    zmiany_ = true;
  }

  void zapisz() {
    if (!gotowe_ || !zmiany_) return;
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_hist", NVS_READWRITE, &h) != ESP_OK) return;
    esp_err_t blad = ESP_OK;
    for (int s = 0; s < CZUJNIKI; s++) {
      if (!dane_[s]) continue;
      char klucz[4] = {'h', char('0' + s), 0};
      esp_err_t e = nvs_set_blob(h, klucz, dane_[s], GODZIN * sizeof(Kubel));
      if (e != ESP_OK) blad = e;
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
    for (int s = 0; s < CZUJNIKI; s++)
      if (dane_[s]) memset(dane_[s], 0, GODZIN * sizeof(Kubel));
    zmiany_ = true;
    zapisz();
  }

  // Statystyki z godzin [start, koniec)
  Wynik zapytaj(int s, uint32_t start, uint32_t koniec) const {
    Wynik w;
    if (!gotowe_ || s < 0 || s >= CZUJNIKI || !dane_[s]) return w;
    int64_t ts = 0, hs = 0;
    uint32_t tn = 0, hn = 0;
    if (koniec - start > (uint32_t) GODZIN) start = koniec - GODZIN;
    for (uint32_t g = start; g < koniec; g++) {
      const Kubel &k = dane_[s][g % GODZIN];
      if (k.godzina != g) continue;
      time_t baza = (time_t) g * 3600;
      if (k.n_t) {
        if (!w.t_ok || k.tmin < w.tmin * 10 - 0.01f) { w.tmin = k.tmin / 10.0f; w.kiedy_tmin = baza + k.m_tmin * 60; }
        if (!w.t_ok || k.tmax > w.tmax * 10 + 0.01f) { w.tmax = k.tmax / 10.0f; w.kiedy_tmax = baza + k.m_tmax * 60; }
        w.t_ok = true;
        ts += k.tsum;
        tn += k.n_t;
      }
      if (k.n_h) {
        if (!w.h_ok || k.hmin < w.hmin * 10 - 0.01f) { w.hmin = k.hmin / 10.0f; w.kiedy_hmin = baza + k.m_hmin * 60; }
        if (!w.h_ok || k.hmax > w.hmax * 10 + 0.01f) { w.hmax = k.hmax / 10.0f; w.kiedy_hmax = baza + k.m_hmax * 60; }
        w.h_ok = true;
        hs += k.hsum;
        hn += k.n_h;
      }
      if ((k.n_t || k.n_h) && w.od == 0) w.od = baza;
    }
    if (tn) w.tavg = ts / 10.0f / tn;
    if (hn) w.havg = hs / 10.0f / hn;
    return w;
  }

  // Dziś od północy
  Wynik dzis(int s, time_t teraz) const { return zapytaj(s, godz_polnocy(teraz), teraz / 3600 + 1); }

  // Serie min/max wykresu (wartości x10); zwraca false, gdy brak danych
  bool wykres(int s, const Zakres &z, bool wilg, int32_t *mins, int32_t *maxs, int32_t &lo, int32_t &hi) const {
    bool jest = false;
    int na_punkt = std::max(1, z.godzin / z.punkty);
    for (int p = 0; p < z.punkty; p++) {
      int32_t mn = INT32_MAX, mx = INT32_MIN;
      for (int j = 0; j < na_punkt; j++) {
        if (!dane_[s]) break;
        uint32_t g = z.start + p * na_punkt + j;
        const Kubel &k = dane_[s][g % GODZIN];
        if (k.godzina != g) continue;
        if (!wilg && k.n_t) { mn = std::min<int32_t>(mn, k.tmin); mx = std::max<int32_t>(mx, k.tmax); }
        if (wilg && k.n_h) { mn = std::min<int32_t>(mn, k.hmin); mx = std::max<int32_t>(mx, k.hmax); }
      }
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
    return jest;
  }

 private:
  // ok. 5 kB na czujnik - tylko dla tych, które naprawdę coś zmierzyły
  bool przydziel_(int s) {
    if (dane_[s]) return true;
    dane_[s] = (Kubel *) calloc(GODZIN, sizeof(Kubel));
    if (!dane_[s]) ESP_LOGE(TAG_H, "Brak pamieci na historie czujnika %d", s);
    return dane_[s] != nullptr;
  }
  bool wczytaj_(nvs_handle_t h, int nr_klucza, int s) {
    char klucz[4] = {'h', char('0' + nr_klucza), 0};
    size_t rozm = 0;
    if (nvs_get_blob(h, klucz, nullptr, &rozm) != ESP_OK || rozm != GODZIN * sizeof(Kubel)) return false;
    if (!przydziel_(s)) return false;
    if (nvs_get_blob(h, klucz, dane_[s], &rozm) != ESP_OK) {
      memset(dane_[s], 0, GODZIN * sizeof(Kubel));
      return false;
    }
    // dawne fałszywe odczyty 85,0 z DS18B20: maksimum godziny zastępuje średnia
    for (int g = 0; s >= DS_PIERWSZY && g < GODZIN; g++) {
      Kubel &k = dane_[s][g];
      if (k.n_t > 1 && k.tmax == 850 && k.tmin < 600) {
        k.tsum -= 850;
        k.n_t--;
        k.tmax = (int16_t) std::max<int32_t>(k.tmin, lroundf((float) k.tsum / k.n_t));
      }
    }
    ESP_LOGI(TAG_H, "Wczytano historie: %s", NAZWY[s]);
    return true;
  }
  Kubel *dane_[CZUJNIKI] = {};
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
  int okres = 0;      // indeks w OKRESY_TXT
  bool wilg = false;  // wykres: false = temperatura, true = wilgotność
  lv_obj_t *chart = nullptr;
  lv_chart_series_t *s_max = nullptr, *s_min = nullptr;
  lv_obj_t *os_gora = nullptr, *os_dol = nullptr, *opis = nullptr;
  lv_obj_t *tab[6][3] = {};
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
  if (a.tm_yday == b.tm_yday && a.tm_year == b.tm_year)
    strftime(buf, sizeof(buf), "dzis %H:%M", &a);
  else if (a.tm_yday == c.tm_yday && a.tm_year == c.tm_year)
    strftime(buf, sizeof(buf), "wczoraj %H:%M", &a);
  else
    strftime(buf, sizeof(buf), "%d.%m %H:%M", &a);
  return buf;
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

// Wykres i tabela istnieją tylko przy otwartym ekranie szczegółów (oszczędność RAM).
inline void usun_szczegoly(lv_obj_t *box_w, lv_obj_t *box_t) {
  if (!sz.chart) return;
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
  bool ds = sz.czujnik >= DS_PIERWSZY;  // DS18B20 - tylko temperatura
  if (ds) sz.wilg = false;
  if (!sz.chart) return;
  lv_label_set_text(tytul, NAZWY[sz.czujnik]);
  std::string tn = std::isnan(t_teraz) ? std::string("--.-°C") : esphome::str_sprintf("%.1f°C", t_teraz);
  if (!ds) tn += std::isnan(h_teraz) ? std::string("  --%") : esphome::str_sprintf("  %.0f%%", h_teraz);
  lv_label_set_text(teraz_lbl, tn.c_str());
  for (int i = 0; i < OKRESOW; i++) {
    if (i == sz.okres) lv_obj_add_state(przyciski[i], LV_STATE_CHECKED);
    else lv_obj_remove_state(przyciski[i], LV_STATE_CHECKED);
  }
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
  bool z_godz = sz.okres <= 2;  // dla 3d / 7d pokazujemy datę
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
  std::string i = w.od ? "Dane od " + kiedy(w.od, teraz) : std::string("Brak danych w tym okresie");
  lv_label_set_text(info, i.c_str());
}

#endif  // BEZ_EKRANU
}  // namespace pogoda
