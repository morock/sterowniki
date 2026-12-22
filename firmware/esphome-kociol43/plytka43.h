// =====================================================================
//  EspTool 4,3" - wspólny program 2,8" na płytce Guition JC4880P443C (ESP32-P4)
//  Ekran 480x800 pracuje poziomo (obrót LVGL 90/270) = 800x480, jak na 7",
//  więc przeliczenie jest to samo co w plytka7.h.
//
//  Ekrany wspólnego programu są rysowane dla 320x240. Na płytce 4,3" ten plik
//  (dołączany jako PIERWSZY, zaraz po lvgl.h) przelicza wszystko, co program
//  ustawia na ekranie:
//    - położenie i szerokość x 2,5, wysokość x 2 (800/320 i 480/240),
//    - odstępy, zaokrąglenia, ramki i grubości linii x 2,
//    - czcionki Montserrat 12/14/16/20 -> 24/28/32/40 (nazwy podmienione,
//      więc pomiary szerokości tekstu też dotyczą dużej czcionki),
//    - duże cyfry 28/36/48 -> plytka43_cyfry.h (48 / 72 / 96).
//  Makra działają tylko w kodzie programu (main.cpp i pliki .h); biblioteka
//  LVGL jest kompilowana osobno i nic nie liczy podwójnie.
//  Wartości specjalne (LV_PCT, LV_SIZE_CONTENT) zostają bez zmian.
// =====================================================================
#pragma once
#include "lvgl.h"

namespace p7 {
// współrzędne "logiczne" (ekran 320x240) -> piksele ekranu 800x480
inline int32_t sx(int32_t v) { return LV_COORD_IS_PX(v) ? (v * 5) / 2 : v; }
inline int32_t sy(int32_t v) { return LV_COORD_IS_PX(v) ? v * 2 : v; }
inline int32_t s2(int32_t v) { return LV_COORD_IS_PX(v) ? v * 2 : v; }
// szerokość tekstu zmierzona dużą czcionką -> jednostki logiczne (do porównań z 320x240)
inline int32_t lx(int32_t v) { return (v * 2) / 5; }
}  // namespace p7

// --- położenie i rozmiar ---
#define lv_obj_set_pos(o, x, y) lv_obj_set_pos((o), p7::sx(x), p7::sy(y))
#define lv_obj_set_x(o, x) lv_obj_set_x((o), p7::sx(x))
#define lv_obj_set_y(o, y) lv_obj_set_y((o), p7::sy(y))
#define lv_obj_set_size(o, w, h) lv_obj_set_size((o), p7::sx(w), p7::sy(h))
#define lv_obj_set_width(o, w) lv_obj_set_width((o), p7::sx(w))
#define lv_obj_set_height(o, h) lv_obj_set_height((o), p7::sy(h))
#define lv_obj_align(o, a, x, y) lv_obj_align((o), (a), p7::sx(x), p7::sy(y))
#define lv_obj_align_to(o, b, a, x, y) lv_obj_align_to((o), (b), (a), p7::sx(x), p7::sy(y))

#define lv_obj_set_style_x(o, v, s) lv_obj_set_style_x((o), p7::sx(v), (s))
#define lv_obj_set_style_y(o, v, s) lv_obj_set_style_y((o), p7::sy(v), (s))
#define lv_obj_set_style_width(o, v, s) lv_obj_set_style_width((o), p7::sx(v), (s))
#define lv_obj_set_style_min_width(o, v, s) lv_obj_set_style_min_width((o), p7::sx(v), (s))
#define lv_obj_set_style_max_width(o, v, s) lv_obj_set_style_max_width((o), p7::sx(v), (s))
#define lv_obj_set_style_height(o, v, s) lv_obj_set_style_height((o), p7::sy(v), (s))
#define lv_obj_set_style_min_height(o, v, s) lv_obj_set_style_min_height((o), p7::sy(v), (s))
#define lv_obj_set_style_max_height(o, v, s) lv_obj_set_style_max_height((o), p7::sy(v), (s))
#define lv_obj_set_style_size(o, w, h, s) lv_obj_set_style_size((o), p7::sx(w), p7::sy(h), (s))

// --- odstępy, zaokrąglenia, ramki, linie (x 2) ---
#define lv_obj_set_style_pad_all(o, v, s) lv_obj_set_style_pad_all((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_hor(o, v, s) lv_obj_set_style_pad_hor((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_ver(o, v, s) lv_obj_set_style_pad_ver((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_gap(o, v, s) lv_obj_set_style_pad_gap((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_top(o, v, s) lv_obj_set_style_pad_top((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_bottom(o, v, s) lv_obj_set_style_pad_bottom((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_left(o, v, s) lv_obj_set_style_pad_left((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_right(o, v, s) lv_obj_set_style_pad_right((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_row(o, v, s) lv_obj_set_style_pad_row((o), p7::s2(v), (s))
#define lv_obj_set_style_pad_column(o, v, s) lv_obj_set_style_pad_column((o), p7::s2(v), (s))
#define lv_obj_set_style_margin_all(o, v, s) lv_obj_set_style_margin_all((o), p7::s2(v), (s))
#define lv_obj_set_style_margin_top(o, v, s) lv_obj_set_style_margin_top((o), p7::s2(v), (s))
#define lv_obj_set_style_margin_bottom(o, v, s) lv_obj_set_style_margin_bottom((o), p7::s2(v), (s))
#define lv_obj_set_style_margin_left(o, v, s) lv_obj_set_style_margin_left((o), p7::s2(v), (s))
#define lv_obj_set_style_margin_right(o, v, s) lv_obj_set_style_margin_right((o), p7::s2(v), (s))
#define lv_obj_set_style_radius(o, v, s) lv_obj_set_style_radius((o), p7::s2(v), (s))
#define lv_obj_set_style_border_width(o, v, s) lv_obj_set_style_border_width((o), p7::s2(v), (s))
#define lv_obj_set_style_outline_width(o, v, s) lv_obj_set_style_outline_width((o), p7::s2(v), (s))
#define lv_obj_set_style_line_width(o, v, s) lv_obj_set_style_line_width((o), p7::s2(v), (s))
#define lv_obj_set_style_arc_width(o, v, s) lv_obj_set_style_arc_width((o), p7::s2(v), (s))

// --- to samo w stylach (style_definitions z YAML i style w plikach .h) ---
#define lv_style_set_x(st, v) lv_style_set_x((st), p7::sx(v))
#define lv_style_set_y(st, v) lv_style_set_y((st), p7::sy(v))
#define lv_style_set_width(st, v) lv_style_set_width((st), p7::sx(v))
#define lv_style_set_height(st, v) lv_style_set_height((st), p7::sy(v))
#define lv_style_set_size(st, w, h) lv_style_set_size((st), p7::sx(w), p7::sy(h))
#define lv_style_set_pad_all(st, v) lv_style_set_pad_all((st), p7::s2(v))
#define lv_style_set_pad_hor(st, v) lv_style_set_pad_hor((st), p7::s2(v))
#define lv_style_set_pad_ver(st, v) lv_style_set_pad_ver((st), p7::s2(v))
#define lv_style_set_pad_gap(st, v) lv_style_set_pad_gap((st), p7::s2(v))
#define lv_style_set_pad_top(st, v) lv_style_set_pad_top((st), p7::s2(v))
#define lv_style_set_pad_bottom(st, v) lv_style_set_pad_bottom((st), p7::s2(v))
#define lv_style_set_pad_left(st, v) lv_style_set_pad_left((st), p7::s2(v))
#define lv_style_set_pad_right(st, v) lv_style_set_pad_right((st), p7::s2(v))
#define lv_style_set_pad_row(st, v) lv_style_set_pad_row((st), p7::s2(v))
#define lv_style_set_pad_column(st, v) lv_style_set_pad_column((st), p7::s2(v))
#define lv_style_set_radius(st, v) lv_style_set_radius((st), p7::s2(v))
#define lv_style_set_border_width(st, v) lv_style_set_border_width((st), p7::s2(v))
#define lv_style_set_outline_width(st, v) lv_style_set_outline_width((st), p7::s2(v))
#define lv_style_set_line_width(st, v) lv_style_set_line_width((st), p7::s2(v))

// --- czcionki: dwa razy większe (wbudowane w LVGL, włączone w YAML ukrytymi napisami) ---
#define lv_font_montserrat_12 lv_font_montserrat_24
#define lv_font_montserrat_14 lv_font_montserrat_28
#define lv_font_montserrat_16 lv_font_montserrat_32
#define lv_font_montserrat_20 lv_font_montserrat_40
