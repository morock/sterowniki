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

static const int MOTYWOW = 15;
static const char *const MOTYW_TXT[MOTYWOW] = {"Ciemny", "Jasny", "Zielony", "Turkusowy", "Czerwony", "Metaliczny",
                                                  "Mietowy", "Morski", "Srebrny", "Szary", "Bursztyn", "Granat",
                                                  "Mieta noc", "Morski noc", "Srebro noc"};  // nowe tylko na końcu
// jasność dołu kafelków i przycisków w % góry (100 = bez przejścia tonalnego)
static const uint8_t MOTYW_CIEN[MOTYWOW] = {100, 100, 100, 100, 100, 60, 100, 100, 84, 100, 100, 100, 100, 100, 84};

static const int KOLOROW = 27;
static constexpr uint32_t PALETA[KOLOROW][MOTYWOW] = {
    // ciemny   jasny     zielony   turkus    czerwony  metalicz. mietowy   morski    srebrny   szary     bursztyn  granat    mieta-n   morski-n  srebro-n
    {0x0E1217, 0xE6EBF1, 0x06140B, 0x03171B, 0x180608, 0x15181B, 0xDDF3E8, 0xCFEFF2, 0xC9CED4, 0x161616, 0x1A1006, 0x050B1F, 0x050807, 0x030809, 0x08090A},  // tło ekranu
    {0x1E2630, 0xFFFFFF, 0x123020, 0x0A363D, 0x3A1217, 0x4A525A, 0xF7FFFB, 0xF2FDFE, 0xF1F3F5, 0x2B2B2B, 0x34220F, 0x101D42, 0x14211C, 0x10232A, 0x1E2226},  // kafelek, karta, wiersz
    {0x2C3846, 0xC9D6E4, 0x1E4A32, 0x125059, 0x561C23, 0x66707B, 0xBFE3D1, 0xA9DDE2, 0xAEB6BE, 0x444444, 0x52371A, 0x1E3368, 0x24443A, 0x1B4450, 0x3A4248},  // kafelek naciśnięty
    {0x2C3642, 0xCFD6DE, 0x1E4630, 0x134B54, 0x52202A, 0x5C6670, 0xC9E6D8, 0xBBE3E7, 0xCBD1D7, 0x3D3D3D, 0x4B3218, 0x1B2E5E, 0x1F3A31, 0x183B45, 0x323A40},  // siatka wykresu
    {0x37474F, 0x5A6B7B, 0x2A5A3E, 0x1B5C66, 0x6A2A32, 0x68727C, 0x3F7F68, 0x2C7681, 0x6B7682, 0x505050, 0x6B4519, 0x28448A, 0x2F6B57, 0x226470, 0x56616B},  // przycisk (napis biały)
    {0x1E88E5, 0x1976D2, 0x2E8B45, 0x0A8794, 0xD03540, 0x3F7CA8, 0x1F9D73, 0x0A97A6, 0x4A7696, 0x7A7A7A, 0xC9730F, 0x2F74E0, 0x1F9D73, 0x0A97A6, 0x4A7696},  // przycisk wyróżniony (napis biały)
    {0xFFFFFF, 0x14191F, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0x10281F, 0x0A2A30, 0x171B20, 0xFFFFFF, 0xFFF4E3, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF, 0xFFFFFF},  // tekst główny
    {0xE0E6EC, 0x2A333D, 0xDDEFE2, 0xDAF0F2, 0xF3E0E1, 0xECF0F4, 0x24453A, 0x1F454C, 0x2C333A, 0xE4E4E4, 0xF2E2CA, 0xDCE6FA, 0xDFF5EB, 0xDCF4F7, 0xE6EAED},  // tekst opisów
    {0xC8D0D8, 0x3C4752, 0xBFDCC8, 0xB9DDE1, 0xE6C6C8, 0xDDE2E7, 0x35584B, 0x33585F, 0x404951, 0xCFCFCF, 0xE3CBA8, 0xB9C9EA, 0xB9DCCD, 0xB4DAE0, 0xC9D0D6},  // min/max temperatury
    {0x8A949E, 0x5D6873, 0x85AD93, 0x7FAFB5, 0xC09194, 0xC3CAD1, 0x557A6B, 0x527A82, 0x5E6872, 0xA0A0A0, 0xBD9C72, 0x8499C6, 0x83AD9B, 0x7CAAB2, 0x96A1AB},  // tekst drugorzędny
    {0x8A96A3, 0x5C6875, 0x86AD95, 0x80AFB7, 0xBF9296, 0xA9B2BB, 0x547969, 0x517981, 0x5D6771, 0x9F9F9F, 0xBC9B71, 0x8398C5, 0x82AC9A, 0x7BA9B1, 0x95A0AA},  // podpowiedzi (na tle ekranu)
    {0x56606B, 0x98A3AE, 0x4D7A5E, 0x3F7C84, 0x8C585D, 0x98A2AC, 0x93B5A7, 0x8FB6BC, 0x9AA4AE, 0x6A6A6A, 0x7E6340, 0x4A5E92, 0x4B6F61, 0x446F77, 0x5E6973},  // ikona nieaktywna
    {0x8AB4F8, 0x1F5FBF, 0x8FE8A6, 0x7FE3EA, 0xFFA3A3, 0xD5E4F2, 0x0F7A58, 0x07687A, 0x2F5873, 0xD8D8D8, 0xFFC266, 0x9CC4FF, 0x7BE8BC, 0x6FE0EC, 0xBCD6EA},  // tytuły
    {0x8FD3FF, 0x0B6FA8, 0x9FE8D8, 0xA5ECF5, 0xFFC2B0, 0xB9E2FB, 0x0B7A86, 0x0B5FA0, 0x0B6FA8, 0xC4C4C4, 0xF5D9A0, 0x8FE3FF, 0x8FEBD6, 0x8AD9FF, 0xA8D4F0},  // wilgotność
    {0xB4E2FF, 0x2F6E93, 0xC2F0E6, 0xC6F3F8, 0xFFD9CE, 0xD0EBFB, 0x2F7480, 0x2C6A94, 0x2F6E93, 0xDADADA, 0xFBE6BE, 0xB8EEFF, 0xBDF5E6, 0xBAE8FF, 0xCBE4F5},  // min/max wilgotności
    {0xFFD166, 0x8A5A00, 0xFFDC73, 0xFFD97A, 0xFFD166, 0xFFE08A, 0x8A5A00, 0x8A5A00, 0x8A5A00, 0xFFD166, 0xFFE14D, 0xFFD166, 0xFFD97A, 0xFFD97A, 0xFFD97A},  // uwaga
    {0x60C060, 0x1E7F35, 0x66E070, 0x62DB8C, 0x72D072, 0x7BE07B, 0x1E7F35, 0x1E7F35, 0x1E7F35, 0x8FC98F, 0xA9CF5A, 0x5FD38A, 0x62D98E, 0x62D98E, 0x78D088},  // stan dobry
    {0x9BE38F, 0x2A7A2E, 0xA8F09C, 0xA4EFB4, 0xA9E59E, 0xB5F2AA, 0x2A7A2E, 0x2A7A2E, 0x2A7A2E, 0xB4D8B0, 0xC3DE8C, 0x9BE3B0, 0xA4EFB4, 0xA4EFB4, 0xA9E3B0},  // OK w dzienniku
    {0xFF5050, 0xC62828, 0xFF7070, 0xFF7474, 0xFF8585, 0xFFA3A3, 0xC62828, 0xC62828, 0xC62828, 0xFF6060, 0xFF6B5A, 0xFF6470, 0xFF7070, 0xFF7070, 0xFF7070},  // błąd
    {0xFF6B6B, 0xC2302E, 0xFF8080, 0xFF8484, 0xFF8F8A, 0xFFAAA6, 0xC2302E, 0xC2302E, 0xC2302E, 0xFF7272, 0xFF7C6C, 0xFF7680, 0xFF8080, 0xFF8080, 0xFF8080},  // alarm w dzienniku
    {0xFF9F80, 0xB0451D, 0xFFB08F, 0xFFB294, 0xFFB08A, 0xFFC7AE, 0xB0451D, 0xB0451D, 0xB0451D, 0xE0B8A8, 0xFFA25C, 0xFFAA8C, 0xFFB08F, 0xFFB08F, 0xFFB08F},  // cieplej
    {0x80C8FF, 0x0A6AB0, 0x8CD4FF, 0x8FCBFF, 0x9CCFFF, 0xA9DCFF, 0x0A6AB0, 0x0A6AB0, 0x0A6AB0, 0xB8C8D8, 0x9FC7D9, 0x86BCFF, 0x8CD4FF, 0x93CCFF, 0x9CCFFF},  // chłodniej
    {0xFF7A59, 0xD84A22, 0xFF8F66, 0xFF9068, 0xFF8A62, 0xFFB294, 0xD84A22, 0xD84A22, 0xD84A22, 0xCCCCCC, 0xFF9436, 0xFF8A66, 0xFF8F66, 0xFF8F66, 0xFF8F66},  // wykres: max
    {0x4FA3FF, 0x1769C8, 0x5CC0FF, 0x66B2FF, 0x70B4FF, 0x9AD0FF, 0x1769C8, 0x1769C8, 0x1769C8, 0x7F7F7F, 0x7FB4CE, 0x4FA3FF, 0x5CC0FF, 0x5FB4FF, 0x70B4FF},  // wykres: min
    {0xC792EA, 0x7B3FA3, 0xD3A6F0, 0xD0A8F2, 0xE0A8F0, 0xDDBDF5, 0x7B3FA3, 0x7B3FA3, 0x7B3FA3, 0xC8C0CC, 0xD9B0C8, 0xC7A2F2, 0xD3A6F0, 0xD3A6F0, 0xD3A6F0},  // fioletowy nagłówek
    {0x8D6E63, 0x8A6A5E, 0x7F6A52, 0x806B60, 0x8F6A50, 0x8C6F60, 0x8A6A5E, 0x8A6A5E, 0x8A6A5E, 0x6E645E, 0x7D5E42, 0x7A6A78, 0x7F6A52, 0x7F6A52, 0x7F6A52},  // przycisk "Wyczyść"
    {0xB23A3A, 0xBE3A3A, 0xB03C3C, 0xB23C40, 0xB8201F, 0xA94444, 0xBE3A3A, 0xBE3A3A, 0xBE3A3A, 0xB23A3A, 0xB03A2C, 0xB83A4C, 0xB03C3C, 0xB03C3C, 0xB03C3C},  // przycisk "Restart"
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
inline int motyw_pokaz = -1;   // pokaz (pokaz.h): motyw na chwilę, bez zapisu
inline bool pokaz = false, pokaz_przyklad = false;  // trwa pokaz: zmyślone osoby i wyniki; wykres dostał przykładowe dane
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
          // i tylko mocne (Metaliczny); delikatny połysk Srebrnego dają same wspólne style
          if (MOTYW_CIEN[motyw] < 70) {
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
