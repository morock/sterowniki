#pragma once
// =====================================================================
//  Język ekranu (v0.47)
//
//  Napisy w programie są po polsku. TL("polski") oddaje tłumaczenie z tabeli we flashu (jezyk_en.h, robi ją
//  narzedzia/jezyk.py z jezyki/en.tsv) albo ten sam napis, gdy tłumaczenia nie ma. RAM-u to nie zajmuje.
//
//  Napis podany w całości do lv_label_set_text i wzór dla str_sprintf tłumaczą się same (makra niżej).
//  TL() trzeba dopisać tylko tam, gdzie napis jest sklejany z kawałków. Porównania (strcmp) i nazwy dla
//  Home Assistanta zostają po polsku.
//
//  Wybór jest w NVS, bo pierwsze napisy powstają, zanim ESPHome wczyta swoje ustawienia. Zmiana = restart.
// =====================================================================
#include <cstdint>
#include <string>
// JEZYK_EN ustawia jezyk_en.yaml (v0.49); bez niego jest sam polski i tabela nie zajmuje flash
#if defined(USE_ESP32) && !defined(BEZ_EKRANU) && defined(JEZYK_EN)  // moduły bez dotykowego ekranu (A16) zostają po polsku
#define JEZYK_EKRANU 1
#endif
#ifdef JEZYK_EKRANU
#include <nvs.h>
#include "esphome/core/helpers.h"
#include "lvgl.h"
#endif
#ifdef JEZYK_EN
#include "jezyk_en.h"
#endif

namespace kolaj {

enum Jezyk : uint8_t { J_POLSKI, J_ANGIELSKI, J_ILE };
static const char *const JEZYK_TXT[J_ILE] = {"Polski", "English"};
#ifndef JEZYK_DOMYSLNY
#define JEZYK_DOMYSLNY 0
#endif
inline int jezyk_ = -1;  // -1 = jeszcze nie wczytany

inline int jezyk() {
  if (jezyk_ >= 0) return jezyk_;
  uint8_t j = JEZYK_DOMYSLNY;
#ifdef JEZYK_EKRANU
  nvs_handle_t h;
  const esp_err_t e = nvs_open("kolaj_jez", NVS_READONLY, &h);
  if (e == ESP_ERR_NVS_NOT_INITIALIZED) return j;  // za wcześnie, następny napis spróbuje znowu
  if (e == ESP_OK) nvs_get_u8(h, "jezyk", &j), nvs_close(h);
#endif
  return jezyk_ = j < J_ILE ? j : 0;
}

inline bool jezyk_zapisz([[maybe_unused]] int j) {
#ifdef JEZYK_EKRANU
  nvs_handle_t h;
  if (nvs_open("kolaj_jez", NVS_READWRITE, &h) != ESP_OK) return false;
  const bool ok = nvs_set_u8(h, "jezyk", j) == ESP_OK && nvs_commit(h) == ESP_OK;
  nvs_close(h);
  return ok;
#else
  return true;
#endif
}

#ifdef JEZYK_EN
inline const char *z_tabeli_(const uint32_t *skrot, const uint16_t *gdzie, const char *tekst, unsigned ile, uint32_t s) {
  unsigned a = 0, b = ile;
  while (a < b) {
    const unsigned m = (a + b) / 2;
    if (skrot[m] < s) a = m + 1;
    else b = m;
  }
  return a < ile && skrot[a] == s ? tekst + gdzie[a] : nullptr;
}
#endif

// format_arg: kompilator nadal sprawdza %d i %s według polskiego napisu, a zgodność tłumaczenia sprawdza jezyk.py
inline const char *TL(const char *t) __attribute__((format_arg(1)));
inline const char *TL(const char *t) {
#ifndef JEZYK_EN
  return t;
#else
  if (!t || !*t || jezyk() == J_POLSKI) return t;
  uint32_t s = 2166136261u;
  for (const char *c = t; *c; c++) s = (s ^ (uint8_t) *c) * 16777619u;
  #ifdef Z_LICZNIK
  if (const char *x = z_tabeli_(LIC_SKROT, LIC_GDZIE, LIC_TEKST, LIC_ILE, s)) return x;
  #endif
  const char *x = z_tabeli_(EN_SKROT, EN_GDZIE, EN_TEKST, EN_ILE, s);
  return x ? x : t;
#endif
}

}  // namespace kolaj

using kolaj::TL;

#ifdef JEZYK_EKRANU
#define lv_label_set_text(napis, ...) lv_label_set_text(napis, ::kolaj::TL(__VA_ARGS__))
#define str_sprintf(wzor, ...) str_sprintf(::kolaj::TL(wzor) __VA_OPT__(, ) __VA_ARGS__)
#endif
