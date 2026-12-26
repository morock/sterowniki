#pragma once
// =====================================================================
//  Blokada dotyku (v0.62): Menu -> Blokada. Przezroczysta zasłona nad wszystkimi stronami i oknami
//  zjada dotknięcia; odblokowuje przytrzymanie zębatki przez 2 sekundy. Budzik da się wyłączyć mimo blokady.
//  Po restarcie dotyk działa normalnie.
// =====================================================================
#include "ekrany.h"

namespace kolaj {

class BlokadaDotyku {
 public:
  static const uint32_t PRZYTRZYMAJ = 2000;
  void (*napis)(const char *) = nullptr;  // krótki komunikat na wierzchu
  bool trwa() const { return tlo_ != nullptr; }
  void zablokuj() {
    if (tlo_) return;
    style_przygotuj();
    tlo_ = u_pole(lv_layer_top(), &st_pusty);
    lv_obj_set_pos(tlo_, 0, 0);
    lv_obj_set_size(tlo_, lv_pct(100), lv_pct(100));
    lv_obj_remove_flag(tlo_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(tlo_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(tlo_, [](lv_event_t *e) { ((BlokadaDotyku *) lv_event_get_user_data(e))->podpowiedz_(); }, LV_EVENT_CLICKED, this);
    zeb_ = u_przycisk(tlo_, LV_SYMBOL_SETTINGS, zeb_cb_, LV_EVENT_PRESSED, 0, 0x5D4037, &pogoda::cyfry_28);
    lv_obj_add_event_cb(zeb_, zeb_cb_, LV_EVENT_PRESSING, nullptr);
    lv_obj_add_event_cb(zeb_, zeb_cb_, LV_EVENT_SHORT_CLICKED, nullptr);
    lv_obj_add_event_cb(zeb_, zeb_cb_, LV_EVENT_RELEASED, nullptr);
    lv_obj_add_event_cb(zeb_, zeb_cb_, LV_EVENT_PRESS_LOST, nullptr);
    lv_obj_set_pos(zeb_, 262, 182);  // dokładnie na zębatce ekranu głównego
    lv_obj_set_size(zeb_, 54, 54);
    podpowiedz_();
  }
  void odblokuj() {
    if (!tlo_) return;
    lv_obj_delete_async(tlo_);
    tlo_ = zeb_ = nullptr;
    if (napis) napis(TL("Dotyk odblokowany"));
  }
  // co 200 ms: okna otwarte później nie mogą wejść nad zasłonę, a budzik ma się dać wyłączyć
  void tick(bool budzik) {
    if (!tlo_) return;
    if (budzik) {
      lv_obj_add_flag(tlo_, LV_OBJ_FLAG_HIDDEN);
      return;
    }
    lv_obj_remove_flag(tlo_, LV_OBJ_FLAG_HIDDEN);
    if (lv_obj_get_index(tlo_) != (int32_t) lv_obj_get_child_count(lv_layer_top()) - 1) lv_obj_move_foreground(tlo_);
  }

 private:
  void podpowiedz_() {
    if (napis) napis(TL("Dotyk zablokowany. Przytrzymaj zebatke 2 sekundy."));
  }
  static void zeb_cb_(lv_event_t *e);
  void zebatka_(lv_event_code_t k) {
    if (!tlo_) return;
    if (k == LV_EVENT_PRESSED) od_ = esphome::millis();
    if (k == LV_EVENT_PRESSED || k == LV_EVENT_RELEASED || k == LV_EVENT_PRESS_LOST) u_przycisk_kolor(zeb_, k == LV_EVENT_PRESSED ? 0x2E7D32 : 0x5D4037);
    if (k == LV_EVENT_SHORT_CLICKED) podpowiedz_();
    if (k != LV_EVENT_PRESSING || esphome::millis() - od_ < PRZYTRZYMAJ) return;
    if (auto *d = lv_indev_active()) lv_indev_wait_release(d);  // puszczenie nie otworzy menu
    odblokuj();
  }
  lv_obj_t *tlo_ = nullptr, *zeb_ = nullptr;
  uint32_t od_ = 0;
};
inline BlokadaDotyku blokada;
inline void BlokadaDotyku::zeb_cb_(lv_event_t *e) { blokada.zebatka_(lv_event_get_code(e)); }

}  // namespace kolaj
