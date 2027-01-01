#pragma once
#include <sys/time.h>
#include <cstring>
#include <string>
#include "driver/uart.h"
#include "esphome/core/log.h"
#include "lvgl.h"
#include "lvgl_private.h"
#include "motywy.h"
namespace pokaz_www {
inline bool jeden = false;  // tylko pierwszy czujnik (polecenie P)
inline void zegar() {  // zawsze ta sama minuta, żeby ten sam ekran dawał ten sam obraz
  pogoda::pokaz = true;
  const timeval t = {1798449840, 0};  // 28.12.2026 10:24
  settimeofday(&t, nullptr);
  lv_display_trigger_activity(nullptr);
}
inline bool polecenie(std::string &p) {
  static std::string b;
  char c;
  while (uart_read_bytes(UART_NUM_0, &c, 1, 0) == 1) {
    if (c != '\n') {
      b += c;
      continue;
    }
    p.swap(b);
    b.clear();
    return true;
  }
  return false;
}
inline std::string napis(lv_obj_t *o) {
  std::string t;
  if (lv_obj_check_type(o, &lv_label_class)) t = lv_label_get_text(o);
  for (uint32_t i = 0; i < lv_obj_get_child_count(o) && t.size() < 60; i++) {
    const std::string n = napis(lv_obj_get_child(o, i));
    if (!n.empty()) t += (t.empty() ? "" : " ") + n;
  }
  for (auto &c : t)
    if (c == '\n' || c == '|') c = ' ';
  return t;
}
inline void przejdz(lv_obj_t *o, lv_area_t okno) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  a.x1 = std::max(a.x1, okno.x1), a.y1 = std::max(a.y1, okno.y1), a.x2 = std::min(a.x2, okno.x2), a.y2 = std::min(a.y2, okno.y2);
  if (a.x2 - a.x1 < 8 || a.y2 - a.y1 < 8) return;
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_CLICKABLE)) {
    int krotko = 0, dlugo = 0;
    for (uint32_t i = 0; i < lv_obj_get_event_count(o); i++) {
      const int f = lv_obj_get_event_dsc(o, i)->filter & ~LV_EVENT_PREPROCESS;
      krotko += f == LV_EVENT_CLICKED || f == LV_EVENT_SHORT_CLICKED || f == LV_EVENT_PRESSED || f == LV_EVENT_RELEASED || f == LV_EVENT_ALL || f == LV_EVENT_VALUE_CHANGED;
      dlugo += f == LV_EVENT_LONG_PRESSED;
    }
    // K x1 y1 x2 y2 rodzaj|napis: 1 = dotknięcie, 2 = tylko przytrzymanie, 0 = zasłania to, co pod spodem
    ESP_LOGI("www", "K %d %d %d %d %d|%s", (int) a.x1, (int) a.y1, (int) a.x2, (int) a.y2, krotko ? 1 : dlugo ? 2 : 0, napis(o).c_str());
  }
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) przejdz(lv_obj_get_child(o, i), a);
}
inline void skrot(lv_obj_t *o, uint32_t &h) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
  auto dodaj = [&h](const void *d, size_t n) { for (size_t i = 0; i < n; i++) h = (h ^ ((const uint8_t *) d)[i]) * 16777619u; };
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  dodaj(&a, sizeof(a));
  const uint32_t k = lv_color_to_u32(lv_obj_get_style_bg_color(o, LV_PART_MAIN)) ^ lv_color_to_u32(lv_obj_get_style_text_color(o, LV_PART_MAIN)) * 7 ^ lv_obj_get_style_bg_opa(o, LV_PART_MAIN) << 24;
  dodaj(&k, sizeof(k));
  if (lv_obj_check_type(o, &lv_label_class)) dodaj(lv_label_get_text(o), strlen(lv_label_get_text(o)));
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) skrot(lv_obj_get_child(o, i), h);
}
inline void podpis(int ekran) {
  uint32_t h = 2166136261u;
  skrot(lv_screen_active(), h);
  skrot(lv_layer_top(), h);
  ESP_LOGI("www", "H %d %08x", ekran, (unsigned) h);
}
// największa przewijana lista, którą widać (na ekranie bywa też mały, przewijany o kilka punktów element)
inline void lista(lv_obj_t *o, lv_obj_t *&naj, int32_t &pole) {
  if (lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN)) return;
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) lista(lv_obj_get_child(o, i), naj, pole);
  if (!lv_obj_has_flag(o, LV_OBJ_FLAG_SCROLLABLE) || lv_obj_get_scroll_dir(o) == LV_DIR_HOR) return;
  if (lv_obj_get_scroll_bottom(o) <= 4 && lv_obj_get_scroll_top(o) <= 4) return;
  const int32_t p = lv_obj_get_width(o) * lv_obj_get_height(o);
  if (p >= pole) naj = o, pole = p;
}
inline lv_obj_t *lista(lv_obj_t *o) {
  lv_obj_t *naj = nullptr;
  int32_t pole = 0;
  lista(o, naj, pole);
  return naj;
}
inline void przewin(int ile) {
  lv_obj_t *l = lista(lv_layer_top());
  if (!l) l = lista(lv_screen_active());
  if (l) lv_obj_scroll_by_bounded(l, 0, -ile, LV_ANIM_OFF);
}
inline void klawisze(int ekran) {
  const lv_area_t c = {0, 0, 319, 239};
  ESP_LOGI("www", "START %d", ekran);
  przejdz(lv_screen_active(), c);
  przejdz(lv_layer_top(), c);
  lv_obj_t *l = lista(lv_layer_top());
  if (!l) l = lista(lv_screen_active());
  ESP_LOGI("www", "KONIEC %d %d", l ? (int) lv_obj_get_scroll_top(l) : 0, l ? (int) lv_obj_get_scroll_bottom(l) : 0);
}
}  // namespace pokaz_www
