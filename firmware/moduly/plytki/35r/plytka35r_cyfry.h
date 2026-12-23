// =====================================================================
//  3,5" rezystancyjny - duże cyfry większe o 1/3 (dołączany zaraz po duze_cyfry.h)
//  28 -> 36, 36 -> 48, 48 -> 64: same cyfry i znaki (font: w YAML), żeby oszczędzić flash.
//  Czego nie mają (zębatka, stopnie słowne), bierze się z Montserrat 26.
//  Wypełniane w on_boot, priorytet 950, zanim LVGL zbuduje ekrany.
// =====================================================================
#pragma once
#include "lvgl.h"

namespace pogoda {
inline lv_font_t cyfry35_28 = p7::f26;
inline lv_font_t cyfry35_36 = p7::f26;
inline lv_font_t cyfry35_48 = p7::f26;
inline void cyfry35_ustaw(const lv_font_t *c36, const lv_font_t *c48, const lv_font_t *c64) {
  if (c36) cyfry35_28 = *c36, cyfry35_28.fallback = &p7::f26;
  if (c48) cyfry35_36 = *c48, cyfry35_36.fallback = &p7::f26;
  if (c64) cyfry35_48 = *c64, cyfry35_48.fallback = &p7::f26;
}
}  // namespace pogoda

#define cyfry_28 cyfry35_28
#define cyfry_36 cyfry35_36
#define cyfry_48 cyfry35_48
