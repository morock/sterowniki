#pragma once
// =====================================================================
//  Wykres na cały ekran (v0.48): ten sam obiekt przenosi się na chwilę nad resztę strony, X go odkłada.
//  Dotykanie wykresu działa w nim tak samo jak w małym. Wymiary w jednostkach ekranu 320x240 (plytka*.h je przelicza).
// =====================================================================
#include <cstring>
#include "lvgl.h"

namespace kolaj {
// v0.95: strzałki do dwóch rogów = "na cały ekran" (w czcionkach LVGL nie ma takiego znaku)
inline void rozwin_rysuj(lv_event_t *e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int r = lv_area_get_height(&a) * 27 / 100, g = r * 2 / 3, x = (a.x1 + a.x2) / 2, y = (a.y1 + a.y2) / 2;
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = lv_color_white();
  d.width = r / 4 + 1;
  d.round_start = d.round_end = 1;
  auto l = [&](int x1, int y1, int x2, int y2) {
    d.p1.x = x + x1, d.p1.y = y + y1, d.p2.x = x + x2, d.p2.y = y + y2;
    lv_draw_line(lv_event_get_layer(e), &d);
  };
  for (int z : {1, -1}) {  // prawy górny i lewy dolny róg
    l(z * r / 4, -z * r / 4, z * r, -z * r);
    l(z * r, -z * r, z * (r - g), -z * r);
    l(z * r, -z * r, z * r, -z * (r - g));
  }
}
class DuzyWykres {
 public:
  bool jest() const { return tlo_ != nullptr; }
  bool (*zapisz)() = nullptr;  // v0.61: przycisk z dyskietką, zapis danych na kartę SD (wykres_sd.h)
  // napis = etykieta na stronie, której treść ma być nad wykresem; może być nullptr
  void otworz(lv_obj_t *o, lv_obj_t *napis) {
    if (jest() || !o) return;
    o_ = o;
    napis_ = napis;
    rodzic_ = lv_obj_get_parent(o);
    miejsce_ = lv_obj_get_index(o);
    x_ = lv_obj_get_style_x(o, LV_PART_MAIN), y_ = lv_obj_get_style_y(o, LV_PART_MAIN);
    w_ = lv_obj_get_style_width(o, LV_PART_MAIN), h_ = lv_obj_get_style_height(o, LV_PART_MAIN);
    ukryty_ = lv_obj_has_flag(o, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_t *s = lv_obj_get_screen(o);
    tlo_ = lv_obj_create(s);
    lv_obj_remove_style_all(tlo_);
    lv_obj_add_flag(tlo_, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(tlo_, 0, 0);
    lv_obj_set_size(tlo_, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(tlo_, lv_color_hex(0x0F1419), 0);
    lv_obj_set_style_bg_opa(tlo_, LV_OPA_COVER, 0);
    lv_obj_remove_flag(tlo_, LV_OBJ_FLAG_SCROLLABLE);
    kopia_ = lv_label_create(tlo_);
    lv_obj_set_pos(kopia_, 6, 6);
    lv_obj_set_size(kopia_, zapisz ? 212 : 260, 16);
    lv_label_set_long_mode(kopia_, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_style_text_font(kopia_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(kopia_, lv_color_hex(0xE0E6EC), 0);
    lv_obj_add_event_cb(przycisk_(272, LV_SYMBOL_CLOSE), [](lv_event_t *e) { lv_async_call([](void *p) { ((DuzyWykres *) p)->zamknij(); }, lv_event_get_user_data(e)); }, LV_EVENT_CLICKED, this);
    if (zapisz)
      lv_obj_add_event_cb(przycisk_(222, LV_SYMBOL_SAVE), [](lv_event_t *e) {
        const bool ok = ((DuzyWykres *) lv_event_get_user_data(e))->zapisz();
        lv_obj_set_style_bg_color(lv_event_get_target_obj(e), lv_color_hex(ok ? 0x2E7D32 : 0xB23A3A), 0);
      }, LV_EVENT_CLICKED, this);
    rosnie_ = lv_obj_get_style_flex_grow(o, LV_PART_MAIN);
    lv_obj_set_flex_grow(o, 0);  // inaczej zostaje wysokość nadana przez układ strony
    lv_obj_update_layout(o);  // LVGL zapomina wysokość z układu dopiero po przeliczeniu
    lv_obj_set_parent(o, tlo_);
    lv_obj_add_flag(o, LV_OBJ_FLAG_IGNORE_LAYOUT);
    lv_obj_set_pos(o, 2, GORA + 3);
    lv_obj_set_size(o, 316, 240 - GORA - 5);
    odswiez();
  }
  void napis(lv_obj_t *n) { napis_ = n; }
  void odswiez() {
    if (!jest()) return;
    const char *t = napis_ ? lv_label_get_text(napis_) : "";
    if (strcmp(t, lv_label_get_text(kopia_))) lv_label_set_text(kopia_, t);
  }
  // wołać przed skasowaniem strony, na której stał wykres
  void zamknij() {
    if (!jest()) return;
    lv_obj_t *t = tlo_;
    tlo_ = nullptr;
    lv_obj_set_parent(o_, rodzic_);
    lv_obj_move_to_index(o_, miejsce_);
    if (!ukryty_) lv_obj_remove_flag(o_, LV_OBJ_FLAG_IGNORE_LAYOUT);
    (lv_obj_set_pos)(o_, x_, y_);  // nawias: zapamiętane punkty ekranu, bez przeliczania
    (lv_obj_set_size)(o_, w_, h_);
    lv_obj_set_flex_grow(o_, rosnie_);
    lv_obj_delete(t);
    o_ = napis_ = rodzic_ = kopia_ = nullptr;
  }

 private:
  static const int GORA = 26;
  lv_obj_t *przycisk_(int x, const char *znak) {
    lv_obj_t *b = lv_button_create(tlo_);
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, 46, GORA);
    lv_obj_set_pos(b, x, 1);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1E88E5), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(b, 6, 0);
    lv_obj_t *t = lv_label_create(b);
    lv_label_set_text(t, znak);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(t, lv_color_hex(0xFFFFFF), 0);
    lv_obj_center(t);
    return b;
  }
  lv_obj_t *tlo_ = nullptr, *o_ = nullptr, *napis_ = nullptr, *rodzic_ = nullptr, *kopia_ = nullptr;
  int32_t miejsce_ = 0, x_ = 0, y_ = 0, w_ = 0, h_ = 0;
  uint8_t rosnie_ = 0;
  bool ukryty_ = false;
};
inline DuzyWykres duzy;
}  // namespace kolaj
