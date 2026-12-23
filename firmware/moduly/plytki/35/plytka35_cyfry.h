// =====================================================================
//  3,5" - duże cyfry większe o 1/3 (dołączany zaraz po duze_cyfry.h)
//  28 -> Montserrat 36 z LVGL (ma też zębatkę), 36 -> 48, 48 -> 64 (font: f35_c64 w YAML,
//  wypełniane w on_boot, priorytet 950, zanim LVGL zbuduje ekrany).
// =====================================================================
#pragma once
#include "lvgl.h"

namespace pogoda {
inline lv_font_t cyfry35_28 = lv_font_montserrat_36;
inline lv_font_t cyfry35_36 = lv_font_montserrat_48;
inline lv_font_t cyfry35_48 = lv_font_montserrat_48;
inline void cyfry35_ustaw(const lv_font_t *c64) {
  if (c64) cyfry35_48 = *c64;
}
}  // namespace pogoda

#define cyfry_28 cyfry35_28
#define cyfry_36 cyfry35_36
#define cyfry_48 cyfry35_48
