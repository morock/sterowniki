// =====================================================================
//  EspTool Pogodynka - motywy kolorystyczne ekranu
//
//  W całym programie kolory podaje się w wersji "ciemnej" (kolumna 0),
//  a kol() / barwa() zamienia je na kolor wybranego motywu.
//  Zmiana motywu: motyw_ustaw() przechodzi po wszystkich elementach ekranu
//  i podmienia kolory stary -> nowy. Dlatego w obrębie jednego motywu
//  każdy kolor musi być INNY (różnica o 1 w jednej składowej wystarczy) -
//  pilnuje tego static_assert na dole tabeli.
// =====================================================================
#pragma once
#include <cstdint>
#include "lvgl.h"

namespace pogoda {

static const int MOTYWOW = 6;
static const char *const MOTYW_TXT[MOTYWOW] = {"Ciemny", "Jasny", "Zielony", "Turkusowy", "Czerwony", "Metaliczny"};
// jasność dołu kafelków i przycisków w % góry (100 = bez przejścia tonalnego)
static const uint8_t MOTYW_CIEN[MOTYWOW] = {100, 100, 100, 100, 100, 60};

static const int KOLOROW = 27;
static constexpr uint32_t PALETA[KOLOROW][MOTYWOW] = {
    // ciemny   jasny     zielony   turkus    czerwony  metaliczny
    {0x0E1217, 0xE6EBF1, 0x06140B, 0x03171B, 0x180608, 0x15181B},  // tło ekranu
    {0x1E2630, 0xFFFFFF, 0x123020, 0x0A363D, 0x3A1217, 0x4A525A},  // kafelek, karta, wiersz
    {0x2C3846, 0xC9D6E4, 0x1E4A32, 0x125059, 0x561C23, 0x66707B},  // kafelek naciśnięty
    {0x2C3642, 0xCFD6DE, 0x1E4630, 0x134B54, 0x52202A, 0x5C6670},  // siatka wykresu
    {0x37474F, 0x5A6B7B, 0x2A5A3E, 0x1B5C66, 0x6A2A32, 0x68727C},  // przycisk (napis biały)
    {0x1E88E5, 0x1976D2, 0x2E8B45, 0x0A8794, 0xD03540, 0x3F7CA8},  // przycisk wyróżniony (napis biały)
    {0xFFFFFF, 0x14191F, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF},  // tekst główny
    {0xE0E6EC, 0x2A333D, 0xDDEFE2, 0xDAF0F2, 0xF3E0E1, 0xECF0F4},  // tekst opisów
    {0xC8D0D8, 0x3C4752, 0xBFDCC8, 0xB9DDE1, 0xE6C6C8, 0xDDE2E7},  // min/max temperatury
    {0x8A949E, 0x5D6873, 0x85AD93, 0x7FAFB5, 0xC09194, 0xC3CAD1},  // tekst drugorzędny
    {0x8A96A3, 0x5C6875, 0x86AD95, 0x80AFB7, 0xBF9296, 0xA9B2BB},  // podpowiedzi (na tle ekranu)
    {0x56606B, 0x98A3AE, 0x4D7A5E, 0x3F7C84, 0x8C585D, 0x98A2AC},  // ikona nieaktywna
    {0x8AB4F8, 0x1F5FBF, 0x8FE8A6, 0x7FE3EA, 0xFFA3A3, 0xD5E4F2},  // tytuły
    {0x8FD3FF, 0x0B6FA8, 0x9FE8D8, 0xA5ECF5, 0xFFC2B0, 0xB9E2FB},  // wilgotność
    {0xB4E2FF, 0x2F6E93, 0xC2F0E6, 0xC6F3F8, 0xFFD9CE, 0xD0EBFB},  // min/max wilgotności
    {0xFFD166, 0x8A5A00, 0xFFDC73, 0xFFD97A, 0xFFD166, 0xFFE08A},  // uwaga
    {0x60C060, 0x1E7F35, 0x66E070, 0x62DB8C, 0x72D072, 0x7BE07B},  // stan dobry
    {0x9BE38F, 0x2A7A2E, 0xA8F09C, 0xA4EFB4, 0xA9E59E, 0xB5F2AA},  // OK w dzienniku
    {0xFF5050, 0xC62828, 0xFF7070, 0xFF7474, 0xFF8585, 0xFFA3A3},  // błąd
    {0xFF6B6B, 0xC2302E, 0xFF8080, 0xFF8484, 0xFF8F8A, 0xFFAAA6},  // alarm w dzienniku
    {0xFF9F80, 0xB0451D, 0xFFB08F, 0xFFB294, 0xFFB08A, 0xFFC7AE},  // cieplej
    {0x80C8FF, 0x0A6AB0, 0x8CD4FF, 0x8FCBFF, 0x9CCFFF, 0xA9DCFF},  // chłodniej
    {0xFF7A59, 0xD84A22, 0xFF8F66, 0xFF9068, 0xFF8A62, 0xFFB294},  // wykres: max
    {0x4FA3FF, 0x1769C8, 0x5CC0FF, 0x66B2FF, 0x70B4FF, 0x9AD0FF},  // wykres: min
    {0xC792EA, 0x7B3FA3, 0xD3A6F0, 0xD0A8F2, 0xE0A8F0, 0xDDBDF5},  // fioletowy nagłówek
    {0x8D6E63, 0x8A6A5E, 0x7F6A52, 0x806B60, 0x8F6A50, 0x8C6F60},  // przycisk "Wyczyść"
    {0xB23A3A, 0xBE3A3A, 0xB03C3C, 0xB23C40, 0xB8201F, 0xA94444},  // przycisk "Restart"
};

constexpr bool paleta_ok() {
  for (int m = 0; m < MOTYWOW; m++)
    for (int a = 0; a < KOLOROW; a++)
      for (int b = a + 1; b < KOLOROW; b++)
        if (PALETA[a][m] == PALETA[b][m]) return false;
  return true;
}
static_assert(paleta_ok(), "motywy.h: w jednym motywie powtarza sie kolor");

inline int motyw = 0;
inline bool motyw_gotowy = false;  // true = ekran już istnieje, można go przemalować

// kolor z wersji ciemnej -> kolor bieżącego motywu (nieznany zostaje bez zmian)
inline uint32_t kol(uint32_t bazowy) {
  for (const auto &w : PALETA)
    if (w[0] == bazowy) return w[motyw];
  return bazowy;
}
inline lv_color_t barwa(uint32_t bazowy) { return lv_color_hex(kol(bazowy)); }

// dół przejścia tonalnego dla danego koloru
inline lv_color_t motyw_cien(lv_color_t c) {
  int p = MOTYW_CIEN[motyw];
  return lv_color_make(c.red * p / 100, c.green * p / 100, c.blue * p / 100);
}
inline lv_grad_dir_t motyw_przejscie() { return MOTYW_CIEN[motyw] < 100 ? LV_GRAD_DIR_VER : LV_GRAD_DIR_NONE; }

// podmiana koloru motywu "stary" na bieżący; false = kolor spoza palety
inline bool motyw_zamien(lv_color_t &c, int stary) {
  uint32_t v = ((uint32_t) c.red << 16) | ((uint32_t) c.green << 8) | c.blue;
  for (const auto &w : PALETA)
    if (w[stary] == v) {
      c = lv_color_hex(w[motyw]);
      return true;
    }
  return false;
}

inline void motyw_styl(lv_style_t *s, uint32_t bazowy) {
  lv_color_t c = barwa(bazowy);
  lv_style_set_bg_color(s, c);
  lv_style_set_bg_grad_color(s, motyw_cien(c));
  lv_style_set_bg_grad_dir(s, motyw_przejscie());
}

inline void motyw_obiekt(lv_obj_t *o, int stary) {
  static const lv_style_selector_t STANY[3] = {LV_PART_MAIN, LV_STATE_PRESSED, LV_STATE_CHECKED};
  static const lv_style_prop_t KOLORY[3] = {LV_STYLE_TEXT_COLOR, LV_STYLE_BG_COLOR, LV_STYLE_LINE_COLOR};
  if (lv_obj_check_type(o, &lv_slider_class)) {
    lv_obj_set_style_bg_color(o, barwa(0x1E88E5), LV_PART_MAIN);
    lv_obj_set_style_bg_color(o, barwa(0x1E88E5), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(o, barwa(0x1E88E5), LV_PART_KNOB);
  } else if (lv_obj_check_type(o, &lv_switch_class)) {
    lv_obj_set_style_bg_color(o, barwa(0x56606B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(o, barwa(0x1E88E5), (lv_style_selector_t) LV_PART_INDICATOR | LV_STATE_CHECKED);
  } else {
    bool ekran = lv_obj_get_parent(o) == nullptr;
    for (auto st : STANY)
      for (auto p : KOLORY) {
        lv_style_value_t v;
        if (lv_obj_get_local_style_prop(o, p, &v, st) != LV_STYLE_RES_FOUND) continue;
        if (!motyw_zamien(v.color, stary)) continue;
        lv_obj_set_local_style_prop(o, p, v, st);
        if (p == LV_STYLE_BG_COLOR && !ekran) {
          // przejście tonalne tylko w motywie, który je ma - każda właściwość to dodatkowy RAM
          if (motyw_przejscie() != LV_GRAD_DIR_NONE) {
            lv_obj_set_style_bg_grad_color(o, motyw_cien(v.color), st);
            if (st == LV_PART_MAIN) lv_obj_set_style_bg_grad_dir(o, motyw_przejscie(), st);
          } else {
            lv_obj_remove_local_style_prop(o, LV_STYLE_BG_GRAD_COLOR, st);
            lv_obj_remove_local_style_prop(o, LV_STYLE_BG_GRAD_DIR, st);
          }
        }
      }
  }
  uint32_t n = lv_obj_get_child_count(o);
  for (uint32_t i = 0; i < n; i++) motyw_obiekt(lv_obj_get_child(o, i), stary);
}

// Przemalowanie wszystkich ekranów. Wspólne style (kafelki, przyciski)
// ustawia wcześniej skrypt motyw_zastosuj przez motyw_styl().
inline void motyw_przemaluj(lv_obj_t *const *ekrany, int ile, int stary) {
  lv_obj_enable_style_refresh(false);
  for (int i = 0; i < ile; i++) motyw_obiekt(ekrany[i], stary);
  lv_obj_enable_style_refresh(true);
  lv_obj_report_style_change(nullptr);
}

}  // namespace pogoda
