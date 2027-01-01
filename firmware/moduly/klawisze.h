// =====================================================================
//  EspTool - wygląd klawiszy (v0.96) i kafelków z tekstem (v0.97), ustawienia obok motywu
//
//  Kolor klawisza dalej daje motyw; tutaj tylko kształt: przejście
//  jasne -> ciemne, połysk, krawędź od spodu, obwódka.
//  Klawisz to każdy przycisk i każdy klikalny kafelek (u_kafel).
//
//  Nic nie kosztuje RAM na klawisz: zamiast stylów w każdym elemencie
//  obiekt dostaje klasę z własnym rysowaniem tła. Przyciski dostają ją
//  same, przez nakładkę na motyw LVGL (klawisze_start).
// =====================================================================
#pragma once
#include <algorithm>
#include <cstdint>
#include "lvgl.h"
#include "lvgl_private.h"
#include "motywy.h"

namespace pogoda {

enum { KL_MOTYW, KL_PLASKIE, KL_METAL, KL_POLYSK, KL_KRAWEDZ, KL_OBWODKA, KL_POLYSK_KR, KL_WKLESLE, KL_ILE };  // zapis w pamięci: nowe tylko na końcu
static const char *const KL_TXT[KL_ILE] = {"Wedlug motywu", "Plaskie", "Metaliczne", "Polysk", "Z krawedzia", "Z obwodka", "Polysk z krawedzia", "Wklesle"};  // wklęsłe tylko dla kafelków
inline int klawisze = KL_MOTYW, kafelki = KL_MOTYW;

inline bool kl_krawedz(int rodzaj = klawisze) { return rodzaj == KL_KRAWEDZ || rodzaj == KL_POLYSK_KR; }

// grubości w pikselach ekranu 320x240; na 4,3" i 7" dwa razy większe
inline int kl_px(int v) {
  static const int S = std::max<int>(1, std::min(lv_display_get_horizontal_resolution(nullptr), lv_display_get_vertical_resolution(nullptr)) / 240);
  return v * S;
}

// p < 0: ciemniej o -p %, p > 0: bliżej bieli o p %. Jasne kolory (jasne motywy) ciemnieją słabiej,
// bo mają ciemny napis.
inline lv_color_t kl_odcien(lv_color_t c, int p) {
  if (p >= 0) return lv_color_mix(lv_color_white(), c, p * 255 / 100);
  if (lv_color_brightness(c) > 150) p = p * 2 / 5;
  return lv_color_mix(lv_color_black(), c, -p * 255 / 100);
}

// wierzch klawisza w kolorze c; w = wciśnięty
inline void kl_wierzch(lv_layer_t *war, const lv_area_t &a, lv_color_t c, int r, lv_opa_t opa, bool w, int rodzaj = klawisze, bool tekst = false) {
  // góra, dół: w górę i w dół od koloru motywu, w %
  static const int8_t G[KL_ILE] = {0, 0, 0, 20, 12, 0, 24, -38}, D[KL_ILE] = {0, 0, -40, -38, 0, -28, -30, 4};
  // pod tekstem przejście łagodniejsze, żeby dało się wygodnie czytać
  lv_color_t g = kl_odcien(c, tekst ? G[rodzaj] * 2 / 3 : G[rodzaj]), d = kl_odcien(c, D[rodzaj]);
  if (w && rodzaj == KL_PLASKIE) g = d = kl_odcien(c, 15);
  else if (w && rodzaj == KL_KRAWEDZ) g = d = kl_odcien(c, -12);
  else if (w) g = kl_odcien(c, -42), d = c;
  lv_draw_rect_dsc_t t;
  lv_draw_rect_dsc_init(&t);
  t.radius = r;
  t.bg_opa = opa;
  t.bg_color = g;
  if (!lv_color_eq(g, d)) {
    t.bg_grad.dir = LV_GRAD_DIR_VER;
    t.bg_grad.stops_count = 2;
    t.bg_grad.stops[0].color = g;
    t.bg_grad.stops[1].color = d;
    t.bg_grad.stops[0].opa = t.bg_grad.stops[1].opa = LV_OPA_COVER;
    t.bg_grad.stops[0].frac = 0;
    t.bg_grad.stops[1].frac = 255;
  }
  lv_draw_rect(war, &t, &a);
  auto kreska = [&](lv_color_t k, int strony, int gr) {
    lv_draw_border_dsc_t b;
    lv_draw_border_dsc_init(&b);
    b.radius = r;
    b.width = kl_px(gr);
    b.color = k;
    b.opa = opa;
    b.side = (lv_border_side_t) strony;
    lv_draw_border(war, &b, &a);
  };
  if (rodzaj == KL_OBWODKA || rodzaj == KL_WKLESLE) {  // wklęsły = światło jak na wciśniętym
    const lv_color_t j = kl_odcien(c, tekst ? 24 : 36), m = kl_odcien(c, -58);
    if (rodzaj == KL_WKLESLE) w = true;
    const int gr = tekst ? 1 : 2;
    kreska(w ? j : m, LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_RIGHT, gr);
    kreska(w ? m : j, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT, gr);
  } else if (!w && (rodzaj == KL_POLYSK || rodzaj == KL_POLYSK_KR)) {
    kreska(kl_odcien(c, tekst ? 40 : 55), LV_BORDER_SIDE_TOP, 1);
  }
}

inline int kl_grubosc(int h) { return kl_px(h < kl_px(24) ? 2 : h < kl_px(70) ? 3 : h < kl_px(120) ? 4 : 5); }

inline void kl_rysuj(lv_event_t *e, const lv_obj_class_t *klasa, int rodzaj, bool tekst) {
  lv_obj_t *o = (lv_obj_t *) lv_event_get_current_target(e);
  lv_layer_t *war = lv_event_get_layer(e);
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  lv_obj_init_draw_rect_dsc(o, LV_PART_MAIN, &d);
  if (d.bg_opa < LV_OPA_50) {  // przezroczysty przycisk (sam napis albo ikona) zostaje jak był
    lv_obj_event_base(klasa, e);
    return;
  }
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  const lv_area_t calosc = a;
  if (kl_krawedz(rodzaj)) {
    const int gr = kl_grubosc(lv_area_get_height(&a));
    lv_draw_rect_dsc_t k;
    lv_draw_rect_dsc_init(&k);
    k.radius = d.radius;
    k.bg_opa = d.bg_opa;
    k.bg_color = kl_odcien(d.bg_color, rodzaj == KL_KRAWEDZ ? -55 : -60);
    // klawisz w dole: cały obiekt jest przesunięty (kl_ruch), więc krawędź jest o tyle niższa
    a.y2 -= std::max<int>(1, gr - (int) lv_obj_get_style_translate_y(o, LV_PART_MAIN));
    lv_draw_rect(war, &k, &calosc);
  }
  kl_wierzch(war, a, d.bg_color, d.radius, d.bg_opa, !tekst && lv_obj_has_state(o, LV_STATE_PRESSED), rodzaj, tekst);
  if (d.border_width > 0 || d.outline_width > 0) {  // ramka zaznaczenia
    d.bg_opa = LV_OPA_TRANSP;
    d.shadow_opa = LV_OPA_TRANSP;
    lv_draw_rect(war, &d, &calosc);
  }
}
// wciśnięty klawisz z krawędzią opada razem z napisem
inline void kl_ruch(lv_event_t *e) {
  const lv_event_code_t c = lv_event_get_code(e);
  lv_obj_t *o = (lv_obj_t *) lv_event_get_current_target(e);
  if (c == LV_EVENT_PRESSED) {
    if (kl_krawedz()) lv_obj_set_style_translate_y(o, kl_px(2), 0);
  } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
    lv_obj_remove_local_style_prop(o, LV_STYLE_TRANSLATE_Y, 0);
  }
}
inline lv_obj_class_t kl_przycisk, kl_kafel, kl_karta;
inline void kl_zdarzenie(const lv_obj_class_t *, lv_event_t *e) {
  const lv_obj_t *o = (const lv_obj_t *) lv_event_get_current_target(e);
  const lv_obj_class_t *klasa = lv_obj_get_class(o) == &kl_przycisk ? &kl_przycisk : &kl_kafel;
  if (klawisze != KL_MOTYW && lv_event_get_code(e) == LV_EVENT_DRAW_MAIN) return kl_rysuj(e, klasa, klawisze, false);
  lv_obj_event_base(klasa, e);
  kl_ruch(e);
}

inline void kl_zdarzenie_karty(const lv_obj_class_t *, lv_event_t *e) {
  if (kafelki != KL_MOTYW && lv_event_get_code(e) == LV_EVENT_DRAW_MAIN) return kl_rysuj(e, &kl_karta, kafelki, true);
  lv_obj_event_base(&kl_karta, e);
}

// klawiatura: jeden obiekt z wieloma klawiszami, każdy rysowany osobno
inline void kl_matryca_cb(lv_event_t *e) {
  if (klawisze == KL_MOTYW) return;
  lv_draw_task_t *z = lv_event_get_draw_task(e);
  lv_draw_fill_dsc_t *f = lv_draw_task_get_fill_dsc(z);
  if (!f || f->base.part != LV_PART_ITEMS || f->opa < LV_OPA_50) return;
  lv_area_t a;
  lv_draw_task_get_area(z, &a);
  const lv_color_t c = f->color;
  if (kl_krawedz()) {
    f->color = kl_odcien(c, -58);
    a.y2 -= kl_px(2);
  }
  kl_wierzch(f->base.layer, a, c, f->radius, f->opa, false);
}

inline void klawisz(lv_obj_t *o) {  // kafelek, który działa jak przycisk
  if (kl_kafel.event_cb && (lv_obj_get_class(o) == &lv_obj_class || lv_obj_get_class(o) == &kl_karta)) o->class_p = &kl_kafel;
}
inline void karta_tekst(lv_obj_t *o) {  // kafelek albo wiersz z tekstem, którego się nie klika
  if (kl_karta.event_cb && lv_obj_get_class(o) == &lv_obj_class) o->class_p = &kl_karta;
}
inline void kl_nadaj(lv_theme_t *, lv_obj_t *o) {
  if (lv_obj_get_class(o) == &lv_button_class) {
    o->class_p = &kl_przycisk;
  } else if (lv_obj_get_class(o) == &lv_buttonmatrix_class) {
    lv_obj_add_event_cb(o, kl_matryca_cb, LV_EVENT_DRAW_TASK_ADDED, nullptr);
    lv_obj_add_flag(o, LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS);
  }
}
// raz, gdy istnieją już ekrany z YAML, a przed budowaniem ekranów w kodzie
inline void klawisze_start() {
  if (kl_przycisk.event_cb) return;
  auto klasa = [](lv_obj_class_t &k, const lv_obj_class_t &baza) {
    k = baza;
    k.base_class = &baza;
    k.constructor_cb = nullptr;
    k.destructor_cb = nullptr;
    k.event_cb = kl_zdarzenie;
  };
  klasa(kl_karta, lv_obj_class);
  kl_karta.event_cb = kl_zdarzenie_karty;
  klasa(kl_przycisk, lv_button_class);
  klasa(kl_kafel, lv_obj_class);
  lv_display_t *w = lv_display_get_default();
  static lv_theme_t *nasz = lv_theme_create();
  if (lv_theme_t *stary = lv_display_get_theme(w)) {
    lv_theme_copy(nasz, stary);  // kolory i czcionki jak w dotychczasowym
    lv_theme_set_parent(nasz, stary);
  }
  lv_theme_set_apply_cb(nasz, kl_nadaj);
  lv_display_set_theme(w, nasz);
  for (uint32_t i = 0; i < w->screen_cnt; i++)
    lv_obj_tree_walk(w->screens[i], [](lv_obj_t *o, void *) {
      kl_nadaj(nullptr, o);
      // kafelki z YAML: tło, zaokrąglenie; klikane = klawisz
      if (lv_obj_get_parent(o) && lv_obj_get_style_bg_opa(o, LV_PART_MAIN) >= LV_OPA_50 && lv_obj_get_style_radius(o, LV_PART_MAIN) > 2)
        lv_obj_get_event_count(o) ? klawisz(o) : karta_tekst(o);
      return LV_OBJ_TREE_WALK_NEXT; }, nullptr);
}

// styl przycisku: miejsce na krawędź od spodu, żeby napis był na środku wierzchu
inline void klawisz_styl(lv_style_t *s, int pad) { lv_style_set_pad_bottom(s, pad + (kl_krawedz() ? 3 : 0)); }

}  // namespace pogoda
