// =====================================================================
//  KolajTool - historia pomiarów (min / max / średnia) z 30 dni
//
//  Dla każdego czujnika trzymamy 720 "kubełków" godzinowych:
//  min, max (z minutą, kiedy wystąpiły), suma i liczba próbek -> średnia.
//  Dane siedzą w PSRAM, a do flash (NVS) zapisywane są raz na godzinę
//  i przed restartem - po wyłączeniu prądu tracimy najwyżej bieżącą godzinę.
//  20 KB na czujnik, zapis 1x/h -> pamięć flash wytrzyma dziesiątki lat.
// =====================================================================
#pragma once
#include <cmath>
#include <cstring>
#include <ctime>
#include <string>
#include "esp_heap_caps.h"
#include "nvs.h"
#include "esphome/core/log.h"
#include "esphome/core/helpers.h"
#include "lvgl.h"

namespace kolaj {

static const char *const TAG_H = "historia";
// 0-3: czujniki DHT (temperatura + wilgotność), 4: sprawność odzysku (tylko wartość "t", w %)
static const int CZUJNIKI = 5;
static const int SPRAWNOSC = 4;
static const int GODZIN = 720;  // 30 dni
// nazwy zależą od trybu modułu (rekuperacja / kocioł) - ustawia je zastosuj_tryb
static const char *const NAZWY_REKUP[CZUJNIKI] = {"Czerpnia", "Wyrzut", "Wyciag z domu", "Nawiew do domu",
                                                  "Sprawnosc odzysku"};
static const char *const NAZWY_KOCIOL[CZUJNIKI] = {"Zewnatrz", "Kotlownia", "Dom", "Nawiew kotlowni",
                                                   "Sprawnosc odzysku"};
inline const char *const *NAZWY = NAZWY_REKUP;
static const int OKRESY_H[4] = {24, 72, 168, 720};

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

class Historia {
 public:
  void init() {
    if (gotowe_) return;
    for (int s = 0; s < CZUJNIKI; s++) {
      dane_[s] = (Kubel *) heap_caps_calloc(GODZIN, sizeof(Kubel), MALLOC_CAP_SPIRAM);
      if (dane_[s] == nullptr) dane_[s] = (Kubel *) calloc(GODZIN, sizeof(Kubel));
    }
    nvs_handle_t h;
    if (nvs_open("kolaj_hist", NVS_READONLY, &h) == ESP_OK) {
      for (int s = 0; s < CZUJNIKI; s++) {
        size_t rozm = GODZIN * sizeof(Kubel);
        char klucz[4] = {'h', char('0' + s), 0};
        if (nvs_get_blob(h, klucz, dane_[s], &rozm) != ESP_OK || rozm != GODZIN * sizeof(Kubel))
          memset(dane_[s], 0, GODZIN * sizeof(Kubel));
      }
      nvs_close(h);
      ESP_LOGI(TAG_H, "Wczytano historie z pamieci flash");
    }
    gotowe_ = true;
  }

  void dodaj(int s, float t, float h, time_t teraz) {
    if (!gotowe_ || s < 0 || s >= CZUJNIKI) return;
    uint32_t g = teraz / 3600;
    if (ostatnia_godz_ != 0 && g != ostatnia_godz_) zapisz();  // minęła pełna godzina
    ostatnia_godz_ = g;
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
    if (nvs_open("kolaj_hist", NVS_READWRITE, &h) != ESP_OK) return;
    for (int s = 0; s < CZUJNIKI; s++) {
      char klucz[4] = {'h', char('0' + s), 0};
      nvs_set_blob(h, klucz, dane_[s], GODZIN * sizeof(Kubel));
    }
    nvs_commit(h);
    nvs_close(h);
    zmiany_ = false;
    ESP_LOGI(TAG_H, "Zapisano historie do pamieci flash");
  }

  Wynik zapytaj(int s, int godzin, time_t teraz) const {
    Wynik w;
    if (!gotowe_) return w;
    uint32_t gn = teraz / 3600;
    int64_t ts = 0, hs = 0;
    uint32_t tn = 0, hn = 0;
    for (int i = 0; i < godzin && i < GODZIN; i++) {
      uint32_t g = gn - i;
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
      if (k.n_t || k.n_h) w.od = baza;
    }
    if (tn) w.tavg = ts / 10.0f / tn;
    if (hn) w.havg = hs / 10.0f / hn;
    return w;
  }

  // Wypełnia serie min/max wykresu (wartości x10); zwraca false, gdy brak danych
  bool wykres(int s, int godzin, time_t teraz, bool wilg, int punktow, int32_t *mins, int32_t *maxs,
              int32_t &lo, int32_t &hi) const {
    bool jest = false;
    uint32_t gn = teraz / 3600;
    int na_punkt = godzin / punktow;
    uint32_t start = gn - godzin + 1;
    for (int p = 0; p < punktow; p++) {
      int32_t mn = INT32_MAX, mx = INT32_MIN;
      for (int j = 0; j < na_punkt; j++) {
        uint32_t g = start + p * na_punkt + j;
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
  Kubel *dane_[CZUJNIKI] = {};
  bool gotowe_ = false;
  bool zmiany_ = false;
  uint32_t ostatnia_godz_ = 0;
};

inline Historia historia;

// ---------------------------------------------------------------------
//  Ekran szczegółów
// ---------------------------------------------------------------------
struct Szczegoly {
  int czujnik = 0;
  int okres = 0;       // indeks w OKRESY_H
  bool wilg = false;   // wykres: false = temperatura, true = wilgotność
  lv_obj_t *chart = nullptr;
  lv_chart_series_t *s_max = nullptr, *s_min = nullptr;
  lv_obj_t *os_gora = nullptr, *os_dol = nullptr;
};
inline Szczegoly sz;

// "dzis 14:20", "wczoraj 05:40" albo "12.11 14:20"
inline std::string kiedy(time_t t, time_t teraz) {
  struct tm a, b;
  localtime_r(&t, &a);
  localtime_r(&teraz, &b);
  char buf[24];
  time_t wczoraj = teraz - 86400;
  struct tm c;
  localtime_r(&wczoraj, &c);
  if (a.tm_yday == b.tm_yday && a.tm_year == b.tm_year)
    strftime(buf, sizeof(buf), "dzis %H:%M", &a);
  else if (a.tm_yday == c.tm_yday && a.tm_year == c.tm_year)
    strftime(buf, sizeof(buf), "wczoraj %H:%M", &a);
  else
    strftime(buf, sizeof(buf), "%d.%m %H:%M", &a);
  return buf;
}

// Krótki opis min/max z ostatnich `godz` godzin do kafelka na stronie głównej.
//   pion:   "max 23.4  min 18.1"     poziom (wąsko): "▲23.4 ▼18.1"
inline std::string minmax_kafelek(int s, bool wilg, int godz, time_t teraz, bool czas_ok, bool krotko) {
  Wynik w;
  if (czas_ok) w = historia.zapytaj(s, godz, teraz);
  bool ok = wilg ? w.h_ok : w.t_ok;
  float mx = wilg ? w.hmax : w.tmax, mn = wilg ? w.hmin : w.tmin;
  const char *f = wilg ? "%.0f" : "%.1f";
  std::string a = ok ? esphome::str_sprintf(f, mx) : std::string("--");
  std::string b = ok ? esphome::str_sprintf(f, mn) : std::string("--");
  if (krotko) return "" + a + "  " + b;
  return "max " + a + "  min " + b;
}

inline void utworz_wykres(lv_obj_t *rodzic) {
  if (sz.chart) return;
  lv_obj_t *c = lv_chart_create(rodzic);
  lv_obj_set_size(c, lv_pct(100), lv_pct(100));
  lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(c, 0, 0);
  lv_obj_set_style_pad_left(c, 44, 0);
  lv_obj_set_style_pad_right(c, 4, 0);
  lv_obj_set_style_pad_ver(c, 8, 0);
  lv_obj_set_style_line_color(c, lv_color_hex(0x2C3642), LV_PART_MAIN);
  lv_obj_set_style_line_width(c, 2, LV_PART_ITEMS);
  lv_obj_set_style_width(c, 0, LV_PART_INDICATOR);
  lv_obj_set_style_height(c, 0, LV_PART_INDICATOR);
  lv_obj_clear_flag(c, LV_OBJ_FLAG_CLICKABLE);
  lv_chart_set_type(c, LV_CHART_TYPE_LINE);
  lv_chart_set_div_line_count(c, 5, 7);
  sz.s_max = lv_chart_add_series(c, lv_color_hex(0xFF7A59), LV_CHART_AXIS_PRIMARY_Y);
  sz.s_min = lv_chart_add_series(c, lv_color_hex(0x4FA3FF), LV_CHART_AXIS_PRIMARY_Y);
  sz.chart = c;
  for (int i = 0; i < 2; i++) {
    lv_obj_t *l = lv_label_create(rodzic);
    lv_obj_set_style_text_color(l, lv_color_hex(0x8A949E), 0);
    lv_obj_align(l, i == 0 ? LV_ALIGN_TOP_LEFT : LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_label_set_text(l, "");
    (i == 0 ? sz.os_gora : sz.os_dol) = l;
  }
}

// Wiersz statystyk do karty: max / min / średnia
inline std::string karta(bool ok, float mx, time_t kmx, float mn, time_t kmn, float avg, const char *jedn,
                         time_t teraz) {
  if (!ok) return "brak danych\nw tym okresie";
  const char *f = (jedn[0] == '%') ? "%.0f" : "%.1f";
  std::string s = " " + esphome::str_sprintf(f, mx) + jedn + "  " + kiedy(kmx, teraz) + "\n";
  s += " " + esphome::str_sprintf(f, mn) + jedn + "  " + kiedy(kmn, teraz) + "\n";
  s += "srednio " + esphome::str_sprintf(f, avg) + jedn;
  return s;
}

inline void odswiez_szczegoly(time_t teraz, bool czas_ok, float t_teraz, float h_teraz, lv_obj_t *tytul,
                              lv_obj_t *teraz_lbl, lv_obj_t *karta_t, lv_obj_t *karta_h, lv_obj_t *ramka_t,
                              lv_obj_t *ramka_h, lv_obj_t *tytul_t, lv_obj_t *info) {
  bool spr = sz.czujnik == SPRAWNOSC;
  if (spr) sz.wilg = false;
  lv_label_set_text(tytul, NAZWY[sz.czujnik]);
  std::string tn;
  if (spr) {
    tn = std::isnan(t_teraz) ? std::string("-- %") : esphome::str_sprintf("%.0f %%", t_teraz);
  } else {
    tn = std::isnan(t_teraz) ? std::string("--.-°C") : esphome::str_sprintf("%.1f°C", t_teraz);
    tn += std::isnan(h_teraz) ? std::string("  --%") : esphome::str_sprintf("  %.0f%%", h_teraz);
  }
  lv_label_set_text(teraz_lbl, tn.c_str());
  lv_label_set_text(tytul_t, spr ? "SPRAWNOSC" : "TEMPERATURA");
  if (spr)
    lv_obj_add_flag(ramka_h, LV_OBJ_FLAG_HIDDEN);
  else
    lv_obj_clear_flag(ramka_h, LV_OBJ_FLAG_HIDDEN);

  // zaznaczona karta = ta, której wykres widać
  lv_obj_set_style_border_width(ramka_t, sz.wilg ? 0 : 2, 0);
  lv_obj_set_style_border_width(ramka_h, sz.wilg ? 2 : 0, 0);

  if (!czas_ok) {
    lv_label_set_text(karta_t, "czekam na\nsynchronizacje\nczasu...");
    lv_label_set_text(karta_h, "");
    lv_label_set_text(info, "Historia zbiera sie po polaczeniu z Wi-Fi");
    return;
  }
  int godz = OKRESY_H[sz.okres];
  Wynik w = historia.zapytaj(sz.czujnik, godz, teraz);
  lv_label_set_text(karta_t,
                    karta(w.t_ok, w.tmax, w.kiedy_tmax, w.tmin, w.kiedy_tmin, w.tavg, spr ? "%" : "°C", teraz).c_str());
  lv_label_set_text(karta_h, karta(w.h_ok, w.hmax, w.kiedy_hmax, w.hmin, w.kiedy_hmin, w.havg, "%", teraz).c_str());

  // wykres: 24h i 3 dni co godzinę, 7 dni co 2 h, 30 dni co 6 h
  static const int PUNKTY[4] = {24, 72, 84, 120};
  int pkt = PUNKTY[sz.okres];
  static int32_t mins[120], maxs[120];
  int32_t lo = 0, hi = 0;
  bool jest = historia.wykres(sz.czujnik, godz, teraz, sz.wilg, pkt, mins, maxs, lo, hi);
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
    const char *jedn = (sz.wilg || spr) ? "%" : "°";
    lv_label_set_text(sz.os_gora, esphome::str_sprintf("%d%s", (int) (hi / 10), jedn).c_str());
    lv_label_set_text(sz.os_dol, esphome::str_sprintf("%d%s", (int) (lo / 10), jedn).c_str());
  }
  std::string i = w.od ? "Dane od " + kiedy(w.od, teraz) : std::string("Brak danych w tym okresie");
  lv_label_set_text(info, i.c_str());
}

}  // namespace kolaj
