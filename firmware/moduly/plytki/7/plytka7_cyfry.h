// =====================================================================
//  EspTool 7" - duże cyfry dwa razy większe (dołączany zaraz po duze_cyfry.h)
//
//  Program używa pogoda::cyfry_28 / cyfry_36 / cyfry_48. Od tego miejsca te nazwy
//  wskazują na czcionki 7": 28 -> Montserrat 48 z LVGL (ma też zębatkę),
//  36 -> 72 i 48 -> 96 (font: f7_c72 / f7_c96 w YAML). Wypełniane w on_boot
//  (priorytet 950), zanim LVGL zbuduje ekrany.
// =====================================================================
#pragma once
#include "lvgl.h"

namespace pogoda {
inline lv_font_t cyfry7_28 = lv_font_montserrat_48;
inline lv_font_t cyfry7_36 = lv_font_montserrat_48;
inline lv_font_t cyfry7_48 = lv_font_montserrat_48;
inline void cyfry7_ustaw(const lv_font_t *c72, const lv_font_t *c96) {
  if (c72) cyfry7_36 = *c72;
  if (c96) cyfry7_48 = *c96;
}
}  // namespace pogoda

#define cyfry_28 cyfry7_28
#define cyfry_36 cyfry7_36
#define cyfry_48 cyfry7_48
