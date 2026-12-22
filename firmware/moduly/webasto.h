#pragma once

#include <cmath>
#include <cstdint>

namespace kolaj {

class Webasto {
 public:
  bool wl = false, alarm = false;
  int timer = 30, temp = 10, alarm_temp = 35, pozostalo = 0;
  float ds[4] = {NAN, NAN, NAN, NAN};

  void start(int min) {
    timer = min;
    pozostalo = timer > 0 ? timer * 60 : 0;
  }

  bool tick() {
    if (!wl) return false;
    alarm = false;
    for (float x : ds)
      if (!std::isnan(x) && x >= alarm_temp) alarm = true;
    if (timer > 0 && pozostalo > 0) {
      pozostalo--;
      if (!pozostalo) {
        wl = false;
        return true;
      }
    }
    return false;
  }

  void buduj(lv_obj_t *l) {
    status = u_napis(l, "", &lv_font_montserrat_16, 0xFFFFFF);
    u_przycisk_szer(l, "Wlacz / wylacz", LV_EVENT_CLICKED, A_WEBASTO_WL, 0x1E88E5);
    timer_label = u_napis(l, "", &lv_font_montserrat_14, 0xFFFFFF);
    temp_label = u_napis(l, "", &lv_font_montserrat_14, 0xFFFFFF);
    alarm_label = u_napis(l, "", &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_t *r = u_rzad(l, 34);
    u_przycisk(r, "-", akcja_cb, LV_EVENT_CLICKED, A_WEBASTO_TIMER_M, 0x2C3846, &lv_font_montserrat_16);
    u_przycisk(r, "+", akcja_cb, LV_EVENT_CLICKED, A_WEBASTO_TIMER_P, 0x2C3846, &lv_font_montserrat_16);
    r = u_rzad(l, 34);
    u_przycisk(r, "-", akcja_cb, LV_EVENT_CLICKED, A_WEBASTO_TEMP_M, 0x2C3846, &lv_font_montserrat_16);
    u_przycisk(r, "+", akcja_cb, LV_EVENT_CLICKED, A_WEBASTO_TEMP_P, 0x2C3846, &lv_font_montserrat_16);
    r = u_rzad(l, 34);
    u_przycisk(r, "-", akcja_cb, LV_EVENT_CLICKED, A_WEBASTO_ALARM_M, 0x2C3846, &lv_font_montserrat_16);
    u_przycisk(r, "+", akcja_cb, LV_EVENT_CLICKED, A_WEBASTO_ALARM_P, 0x2C3846, &lv_font_montserrat_16);
    for (int i = 0; i < 4; i++)
      ds_label[i] = u_napis(l, "", &lv_font_montserrat_14, 0xC8D0D8);
    odswiez();
  }

  void odswiez() {
    if (!status) return;
    lv_label_set_text(status, wl ? "Webasto: WLACZONE" : "Webasto: WYLACZONE");
    lv_obj_set_style_text_color(status, barwa(wl ? 0x2E7D32 : 0xC8D0D8), 0);
    if (timer_label)
      lv_label_set_text(timer_label, esphome::str_sprintf("Timer: %d min%s", timer,
                                                         wl && timer > 0 ? esphome::str_sprintf(" (%d s)", pozostalo).c_str() : "").c_str());
    if (temp_label)
      lv_label_set_text(temp_label, esphome::str_sprintf("Temperatura startu: %d C", temp).c_str());
    if (alarm_label)
      lv_label_set_text(alarm_label, esphome::str_sprintf("Alarm: %d C%s", alarm_temp, alarm ? "  ALARM!" : "").c_str());
    for (int i = 0; i < 4; i++)
      if (ds_label[i])
        lv_label_set_text(ds_label[i], std::isnan(ds[i]) ? esphome::str_sprintf("DS%d: brak", i + 1).c_str()
                                                         : esphome::str_sprintf("DS%d: %.1f C", i + 1, ds[i]).c_str());
  }

 private:
  lv_obj_t *status = nullptr, *timer_label = nullptr, *temp_label = nullptr, *alarm_label = nullptr;
  lv_obj_t *ds_label[4] = {};
};

inline Webasto webasto;

}  // namespace kolaj
