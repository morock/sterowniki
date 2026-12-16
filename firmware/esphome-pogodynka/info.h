// =====================================================================
//  EspTool Pogodynka - ekran serwisowy (informacje o urządzeniu)
//  Wiersze "klucz ...... wartość" budowane w C++, pogrupowane w karty.
//  (na bazie KolajTool v0.15, dostosowane do ESP32 bez PSRAM)
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "sdkconfig.h"
#include "esphome/core/helpers.h"
#include "lvgl.h"
#include "motywy.h"

namespace pogoda {

enum InfoPole {
  I_NAZWA, I_PROGRAM, I_KOMPILACJA, I_ESPHOME, I_PLYTKA, I_EKRAN, I_UKLAD, I_FLASH, I_RAM, I_TEMP,
  I_START, I_UPTIME, I_PRZYCZYNA, I_RESTARTY, I_CZAS,
  I_SSID, I_POLACZONO, I_SYGNAL, I_IP, I_MAC, I_HA, I_ROZLACZENIA,
  I_SD_STAN, I_SD_KARTA, I_SD_POJ, I_SD_WOLNE, I_SD_ZAPIS,
  I_DHT1, I_DHT2, I_SWIATLO, I_DOTYK, I_DOTYK_TRYB,
  I_LICZBA
};
inline lv_obj_t *info_wart[I_LICZBA] = {};

inline lv_obj_t *info_karta(lv_obj_t *rodzic, const char *tytul, uint32_t kolor) {
  lv_obj_t *k = lv_obj_create(rodzic);
  lv_obj_set_width(k, lv_pct(100));
  lv_obj_set_height(k, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_color(k, barwa(0x1E2630), 0);
  lv_obj_set_style_radius(k, 8, 0);
  lv_obj_set_style_border_width(k, 0, 0);
  lv_obj_set_style_pad_all(k, 6, 0);
  lv_obj_set_style_pad_row(k, 2, 0);
  lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *t = lv_label_create(k);
  lv_label_set_text(t, tytul);
  lv_obj_set_style_text_color(t, barwa(kolor), 0);
  return k;
}

inline void info_wiersz(lv_obj_t *karta, InfoPole p, const char *klucz) {
  lv_obj_t *r = lv_obj_create(karta);
  lv_obj_set_width(r, lv_pct(100));
  lv_obj_set_height(r, LV_SIZE_CONTENT);
  lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(r, 0, 0);
  lv_obj_set_style_pad_all(r, 0, 0);
  lv_obj_set_style_pad_column(r, 6, 0);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *k = lv_label_create(r);
  lv_label_set_text(k, klucz);
  lv_obj_set_width(k, 96);
  lv_obj_set_style_text_color(k, barwa(0x8A949E), 0);
  lv_obj_t *v = lv_label_create(r);
  lv_label_set_text(v, "--");
  lv_obj_set_flex_grow(v, 1);
  lv_label_set_long_mode(v, LV_LABEL_LONG_DOT);
  lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_style_text_color(v, barwa(0xFFFFFF), 0);
  info_wart[p] = v;
}

inline void info_utworz(lv_obj_t *lista) {
  if (info_wart[I_NAZWA]) return;
  lv_obj_set_scroll_dir(lista, LV_DIR_VER);
  lv_obj_t *k = info_karta(lista, "CZUJNIKI", 0xFF9F80);
  info_wiersz(k, I_DHT1, "IO22");
  info_wiersz(k, I_DHT2, "IO27");
  info_wiersz(k, I_SWIATLO, "Swiatlo (IO34)");
  info_wiersz(k, I_DOTYK, "Dotyk");
  info_wiersz(k, I_DOTYK_TRYB, "Dotyk - tryb");
  k = info_karta(lista, "URZADZENIE", 0x8AB4F8);
  info_wiersz(k, I_NAZWA, "Nazwa");
  info_wiersz(k, I_PROGRAM, "Program");
  info_wiersz(k, I_KOMPILACJA, "Kompilacja");
  info_wiersz(k, I_ESPHOME, "ESPHome");
  info_wiersz(k, I_PLYTKA, "Plytka");
  info_wiersz(k, I_EKRAN, "Ekran");
  info_wiersz(k, I_UKLAD, "Uklad");
  info_wiersz(k, I_FLASH, "Pamiec");
  info_wiersz(k, I_RAM, "Wolny RAM");
  info_wiersz(k, I_TEMP, "Temp. ukladu");
  k = info_karta(lista, "PRACA", 0x9BE38F);
  info_wiersz(k, I_START, "Ostatni start");
  info_wiersz(k, I_UPTIME, "Czas pracy");
  info_wiersz(k, I_PRZYCZYNA, "Przyczyna");
  info_wiersz(k, I_RESTARTY, "Starty lacznie");
  info_wiersz(k, I_CZAS, "Zegar");
  k = info_karta(lista, "SIEC", 0xFFD166);
  info_wiersz(k, I_SSID, "Wi-Fi");
  info_wiersz(k, I_POLACZONO, "Polaczono");
  info_wiersz(k, I_SYGNAL, "Sygnal");
  info_wiersz(k, I_IP, "Adres IP");
  info_wiersz(k, I_MAC, "MAC");
  info_wiersz(k, I_HA, "Home Assistant");
  info_wiersz(k, I_ROZLACZENIA, "Zaniki Wi-Fi");
  k = info_karta(lista, "KARTA SD", 0x8FD3FF);
  info_wiersz(k, I_SD_STAN, "Stan");
  info_wiersz(k, I_SD_KARTA, "Karta");
  info_wiersz(k, I_SD_POJ, "Pojemnosc");
  info_wiersz(k, I_SD_WOLNE, "Wolne");
  info_wiersz(k, I_SD_ZAPIS, "Zapis");
  motyw_obiekt(lista, motyw);  // przejścia tonalne motywu metalicznego
}

// Ekran Info zajmuje ok. 25 kB, więc istnieje tylko wtedy, gdy jest otwarty.
inline void info_usun(lv_obj_t *lista) {
  if (!info_wart[I_NAZWA]) return;
  for (auto &w : info_wart) w = nullptr;
  lv_obj_clean(lista);
}

inline void info_ustaw(InfoPole p, const std::string &s) {
  if (info_wart[p]) lv_label_set_text(info_wart[p], s.c_str());
}
inline void info_kolor(InfoPole p, uint32_t kolor) {
  if (info_wart[p]) lv_obj_set_style_text_color(info_wart[p], barwa(kolor), 0);
}

// --- pomocnicze teksty ---
inline std::string czas_trwania(uint32_t s) {
  uint32_t d = s / 86400, h = (s % 86400) / 3600, m = (s % 3600) / 60;
  if (d) return esphome::str_sprintf("%u d %u h %u min", (unsigned) d, (unsigned) h, (unsigned) m);
  if (h) return esphome::str_sprintf("%u h %u min", (unsigned) h, (unsigned) m);
  return esphome::str_sprintf("%u min %u s", (unsigned) m, (unsigned) (s % 60));
}

inline std::string data_godzina(time_t t) {
  struct tm a;
  localtime_r(&t, &a);
  char b[24];
  strftime(b, sizeof(b), "%d.%m.%Y %H:%M", &a);
  return b;
}

inline const char *przyczyna_startu() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "wlaczenie zasilania";
    case ESP_RST_SW: return "restart programowy";
    case ESP_RST_PANIC: return "blad programu";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return "spadek napiecia";
    case ESP_RST_EXT: return "przycisk RST";
    case ESP_RST_DEEPSLEEP: return "wybudzenie";
    default: return "nieznana";
  }
}

// "Dec 10 2026" + "23:30:12" -> "10.12.2026 23:30"
inline std::string data_kompilacji() {
  static const char *M = "JanFebMarAprMayJunJulAugSepOctNovDec";
  const char *d = __DATE__;
  char mies[4] = {d[0], d[1], d[2], 0};
  int m = (strstr(M, mies) - M) / 3 + 1;
  int dzien = atoi(d + 4);
  return esphome::str_sprintf("%02d.%02d.%s %.5s", dzien, m, d + 7, __TIME__);
}

inline std::string opis_ukladu() {
  esp_chip_info_t ci;
  esp_chip_info(&ci);
  return esphome::str_sprintf("ESP32 v%d.%d, %dx %d MHz", ci.revision / 100, ci.revision % 100, ci.cores,
                              CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ);
}

inline std::string opis_pamieci() {
  uint32_t flash = 0;
  esp_flash_get_size(nullptr, &flash);
  return esphome::str_sprintf("flash %u MB, bez PSRAM", (unsigned) (flash >> 20));
}

// wolny RAM teraz / najmniej od startu / największy wolny blok
inline std::string opis_ram() {
  return esphome::str_sprintf("%u kB (min %u, blok %u)",
                              (unsigned) (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
                              (unsigned) (heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024),
                              (unsigned) (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024));
}

inline std::string opis_sygnalu(float rssi, uint32_t &kolor) {
  if (std::isnan(rssi)) { kolor = 0x8A949E; return "--"; }
  int proc = std::max(0, std::min(100, 2 * ((int) rssi + 100)));
  const char *ocena;
  if (rssi >= -55) { ocena = "doskonaly"; kolor = 0x60C060; }
  else if (rssi >= -67) { ocena = "dobry"; kolor = 0x9BE38F; }
  else if (rssi >= -75) { ocena = "sredni"; kolor = 0xFFD166; }
  else { ocena = "slaby"; kolor = 0xFF5050; }
  return esphome::str_sprintf("%.0f dBm %d%% %s", rssi, proc, ocena);
}

}  // namespace pogoda
