// =====================================================================
//  Kocioł 2,8" - zrzut ekranu na odległość (przez log API)
//
//  Płytka nie ma pamięci na cały obraz, dlatego akcja "zrzut" rysuje ponownie
//  tylko podany pas ekranu, a gotowe piksele idą do logu jako powtórzenia
//  koloru: RRRRNN (kolor RGB565 i liczba pikseli, szesnastkowo).
//  Obraz składa skrypt narzedzia/zrzut.py.
// =====================================================================
#pragma once
#include <cstdio>
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "lvgl.h"

namespace kolaj {

inline bool zrzut_wl = false;

inline void zrzut_flush(lv_event_t *e) {
  if (!zrzut_wl) return;
  auto *d = (lv_display_t *) lv_event_get_target(e);
  auto *a = (const lv_area_t *) lv_event_get_param(e);
  lv_draw_buf_t *b = lv_display_get_buf_active(d);
  if (!a || !b) return;
  const int w = lv_area_get_width(a), n = w * lv_area_get_height(a);
  const uint32_t krok = lv_draw_buf_width_to_stride(w, lv_display_get_color_format(d));
  auto px = [&](int i) { return *(const uint16_t *) (b->data + (i / w) * krok + (i % w) * 2); };
  char t[300];
  int i = 0;
  while (i < n) {
    int od = i, p = 0;
    while (i < n && p < (int) sizeof(t) - 8) {
      uint16_t c = px(i);
      int ile = 1;
      while (i + ile < n && ile < 255 && px(i + ile) == c) ile++;
      p += snprintf(t + p, sizeof(t) - p, "%04X%02X", c, ile);
      i += ile;
    }
#ifdef PLYTKA7
    esphome::App.feed_wdt();  // 800x480: samo wypisywanie trwa dłużej niż pozwala strażnik (restart w 0.80)
#endif
    ESP_LOGI("zrzut", "Z %d %d %d %d %s", (int) a->x1, (int) a->y1, w, od, t);
  }
}

inline void zrzut_pas(int y, int wys) {
  static bool gotowe = false;
  if (!gotowe) lv_display_add_event_cb(lv_display_get_default(), zrzut_flush, LV_EVENT_FLUSH_START, nullptr);
  gotowe = true;
  lv_refr_now(nullptr);  // zaległe zmiany najpierw, bez zapisu do logu
  lv_area_t a = {0, y, lv_display_get_horizontal_resolution(nullptr) - 1, y + wys - 1};
  lv_obj_invalidate_area(lv_screen_active(), &a);
  zrzut_wl = true;
  lv_refr_now(nullptr);
  zrzut_wl = false;
  ESP_LOGI("zrzut", "K %d", y);
}

// Próbne dotknięcie (120 ms) przez osobne, wirtualne urządzenie wskazujące LVGL - do sprawdzania ekranów na odległość.
inline void dotyk_proba(int x, int y) {
  static lv_point_t p;
  static uint32_t od = 0;
  static lv_indev_t *d = nullptr;
  if (x < 0) od = esphome::millis() - 1000;  // samo przygotowanie urządzenia, bez dotykania
  else p.x = x, p.y = y, od = esphome::millis();
  if (d) return;
  d = lv_indev_create();
  lv_indev_set_type(d, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(d, [](lv_indev_t *, lv_indev_data_t *w) {
    w->point = p;
    w->state = esphome::millis() - od < 120 ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  });
}

}  // namespace kolaj
