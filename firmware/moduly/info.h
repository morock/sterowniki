// =====================================================================
//  EspTool Pogodynka - ekran serwisowy (informacje o urządzeniu)
//  Wiersze "klucz ...... wartość" budowane w C++, pogrupowane w karty.
//  (na bazie KolajTool v0.15, dostosowane do ESP32 bez PSRAM)
// =====================================================================
#pragma once
#include <algorithm>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include "jezyk.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_image_format.h"
#include "esp_ota_ops.h"
#include "esp_heap_caps.h"
#include "esp_system.h"
#include "sdkconfig.h"
#include "esphome/core/helpers.h"
#include "lvgl.h"
#include "logo.h"
#include "motywy.h"
#include "pamiec.h"

namespace pogoda {

enum InfoPole {
  I_NAZWA, I_PROGRAM, I_AWARYJNY, I_KOMPILACJA, I_ESPHOME, I_PLYTKA, I_EKRAN, I_UKLAD, I_FLASH, I_MIEJSCE, I_EEPROM, I_RAM, I_TEMP,
  I_START, I_UPTIME, I_PRZYCZYNA, I_RESTARTY, I_CZAS,
  I_SSID, I_POLACZONO, I_SYGNAL, I_IP, I_MAC, I_HA, I_ROZLACZENIA,
  I_SD_STAN, I_SD_KARTA, I_SD_POJ, I_SD_WOLNE, I_SD_ZAPIS,
  I_DHT1, I_DHT2, I_SWIATLO, I_DOTYK, I_DOTYK_TRYB,
  I_LICZBA
};
// Cała karta to dwa wielowierszowe napisy (klucze, wartości) zamiast trzech elementów na
// każdy wiersz: ok. 5 kB zamiast 25 kB. Kolory wartości przez znaczniki #RRGGBB ...#.
struct InfoDane {
  struct Karta {
    lv_obj_t *wart;
    uint8_t pola[12], ile;
  } k[5];
  int kart = 0;
  std::string txt[I_LICZBA];
  uint32_t kol[I_LICZBA];
  bool czeka = false;  // zamówione odświeżenie napisów
};
inline InfoDane *info_d = nullptr;
inline const char *io1_txt = "IO22";  // pin pierwszego czujnika (substitutions: io_dht1)

inline void info_zloz(void *) {
  if (!info_d) return;
  info_d->czeka = false;
  for (int i = 0; i < info_d->kart; i++) {
    auto &k = info_d->k[i];
    std::string t;
    for (int j = 0; j < k.ile; j++) {
      int p = k.pola[j];
      if (j) t += "\n";
      t += esphome::str_sprintf("#%06X ", (unsigned) kol(info_d->kol[p]));
      for (char c : info_d->txt[p]) t += c == '#' ? '/' : c;
      t += "#";
    }
    if (strcmp(lv_label_get_text(k.wart), TL(t.c_str())) != 0) lv_label_set_text(k.wart, t.c_str());
  }
}
inline void info_odswiez() {  // raz na koniec obiegu, a nie po każdym polu
  if (!info_d || info_d->czeka) return;
  info_d->czeka = true;
  lv_async_call(info_zloz, nullptr);
}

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

struct InfoPara {
  InfoPole p;
  const char *klucz;
};
inline void info_pola(lv_obj_t *karta, std::initializer_list<InfoPara> pary) {
  lv_obj_t *r = lv_obj_create(karta);
  lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(r, 0, 0);
  lv_obj_set_style_pad_all(r, 0, 0);
  lv_obj_set_style_pad_column(r, 4, 0);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
  auto &k = info_d->k[info_d->kart++];
  std::string t;
  k.ile = 0;
  for (const auto &x : pary) {
    if (k.ile >= sizeof(k.pola)) break;
    if (k.ile) t += "\n";
    t += x.klucz;
    k.pola[k.ile++] = x.p;
  }
  lv_obj_t *l = lv_label_create(r);
  lv_label_set_text(l, t.c_str());
  lv_obj_set_style_text_color(l, barwa(0x8A949E), 0);
  lv_obj_set_style_text_line_space(l, 3, 0);
  lv_obj_add_flag(l, LV_OBJ_FLAG_IGNORE_LAYOUT);  // wartości mają całą szerokość, więc długa zajmuje też miejsce za krótkim opisem
  k.wart = lv_label_create(r);
  lv_label_set_recolor(k.wart, true);
  lv_label_set_text(k.wart, "");
  lv_label_set_long_mode(k.wart, LV_LABEL_LONG_CLIP);
  lv_obj_set_width(k.wart, lv_pct(100));
  lv_obj_set_style_text_align(k.wart, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_set_style_text_color(k.wart, barwa(0xFFFFFF), 0);
  lv_obj_set_style_text_line_space(k.wart, 3, 0);
}

inline void (*info_naglowek)(lv_obj_t *lista) = nullptr;  // przyciski nad kartami (kociol.yaml)
inline void info_utworz(lv_obj_t *lista) {
  if (info_d) return;
  info_d = new InfoDane;
  for (int i = 0; i < I_LICZBA; i++) {
    info_d->txt[i] = "--";
    info_d->kol[i] = 0xFFFFFF;
  }
  lv_obj_set_scroll_dir(lista, LV_DIR_VER);
  if (info_naglowek) info_naglowek(lista);
  {  // logo i nazwa projektu
    lv_obj_t *k = info_karta(lista, "Bociek", 0xFFFFFF), *t = lv_label_create(k);
    lv_obj_set_style_pad_left(k, 62, 0);
    lv_obj_set_style_min_height(k, 60, 0);
    lv_obj_set_flex_align(k, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_width(t, lv_pct(100));
    lv_label_set_text(t, TL("Twoj dom pod dobrym skrzydlem"));
    lv_obj_set_style_text_color(t, barwa(0x8A949E), 0);
    lv_obj_add_event_cb(k, [](lv_event_t *e) {
      lv_draw_image_dsc_t d;
      lv_draw_image_dsc_init(&d);
      d.src = &LOGO;
      lv_area_t a;
      lv_obj_get_coords(lv_event_get_target_obj(e), &a);
      a.x1 += 6, a.y1 += 6, a.x2 = a.x1 + 47, a.y2 = a.y1 + 47;
      lv_draw_image(lv_event_get_layer(e), &d, &a);
    }, LV_EVENT_DRAW_POST, nullptr);
  }
  info_pola(info_karta(lista, TL("CZUJNIKI"), 0xFF9F80),
            {{I_DHT1, io1_txt}, {I_DHT2, "IO27"}, {I_SWIATLO, TL("Swiatlo")}, {I_DOTYK, TL("Dotyk")}, {I_DOTYK_TRYB, TL("Dotyk-tryb")}});
  info_pola(info_karta(lista, TL("URZADZENIE"), 0x8AB4F8),
            {{I_NAZWA, TL("Nazwa")}, {I_PROGRAM, TL("Program")},
#ifdef Z_AWARYJNYM
             {I_AWARYJNY, TL("Awaryjny")},
#endif
             {I_KOMPILACJA, TL("Kompilacja")}, {I_ESPHOME, "ESPHome"}, {I_PLYTKA, TL("Plytka")},
             {I_EKRAN, TL("Ekran")}, {I_UKLAD, TL("Uklad")}, {I_FLASH, TL("Pamiec")}, {I_MIEJSCE, TL("Wolne na program")}, {I_EEPROM, TL("Wolny EEPROM")},
             {I_RAM, TL("Wolny RAM")}, {I_TEMP, "Temp."}});
  info_pola(info_karta(lista, TL("PRACA"), 0x9BE38F),
            {{I_START, TL("Ost. start")}, {I_UPTIME, TL("Czas pracy")}, {I_PRZYCZYNA, TL("Przyczyna")}, {I_RESTARTY, TL("Starty")}, {I_CZAS, TL("Zegar")}});
  info_pola(info_karta(lista, TL("SIEC"), 0xFFD166),
            {{I_SSID, "Wi-Fi"}, {I_POLACZONO, TL("Polaczono")}, {I_SYGNAL, TL("Sygnal")}, {I_IP, TL("Adres IP")}, {I_MAC, "MAC"},
             {I_HA, "Home Assist."}, {I_ROZLACZENIA, TL("Zaniki Wi-Fi")}});
  info_pola(info_karta(lista, TL("KARTA SD"), 0x8FD3FF),
            {{I_SD_STAN, TL("Stan")}, {I_SD_KARTA, TL("Karta")}, {I_SD_POJ, TL("Pojemnosc")}, {I_SD_WOLNE, TL("Wolne")}, {I_SD_ZAPIS, TL("Zapis")}});
  motyw_obiekt(lista, motyw);  // przejścia tonalne motywu metalicznego
}

// Ekran Info istnieje tylko wtedy, gdy jest otwarty.
inline void info_usun(lv_obj_t *lista) {
  if (!info_d) return;
  delete info_d;
  info_d = nullptr;
  lv_obj_clean(lista);
}

inline void info_ustaw(InfoPole p, const std::string &s) {
  if (!info_d) return;
  info_d->txt[p] = s;
  info_odswiez();
}
inline void info_kolor(InfoPole p, uint32_t kolor) {
  if (!info_d) return;
  info_d->kol[p] = kolor;
  info_odswiez();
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
    case ESP_RST_POWERON: return TL("wlaczenie zasilania");
    case ESP_RST_SW: return TL("restart programowy");
    case ESP_RST_PANIC: return TL("blad programu");
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_BROWNOUT: return TL("spadek napiecia");
    case ESP_RST_EXT: return TL("przycisk RST");
    case ESP_RST_DEEPSLEEP: return TL("wybudzenie");
    default: return TL("nieznana");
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
// v0.52: ile zostało na większy program (rozmiar partycji minus wgrany program)
inline std::string opis_miejsca() {
  static uint32_t zajete = 0;  // nie zmienia się w trakcie pracy
  const esp_partition_t *p = esp_ota_get_running_partition();
  if (!p) return "--";
  if (!zajete) {
    const esp_partition_pos_t poz = {p->address, p->size};
    esp_image_metadata_t m = {};
    if (esp_image_get_metadata(&poz, &m) != ESP_OK) return "--";
    zajete = m.image_len;
  }
  return esphome::str_sprintf("%u z %u kB (%u%%)", (unsigned) ((p->size - zajete) / 1024), (unsigned) (p->size / 1024), (unsigned) ((uint64_t) (p->size - zajete) * 100 / p->size));
}
inline std::string opis_eeprom() {
  unsigned ile, z;
  if (!pamiec.zajete(ile, z)) return "--";
  return esphome::str_sprintf("%u z %u kB (%u%%)", (z - ile) / 1024, z / 1024, 100 - ile * 100 / z);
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
  if (rssi >= -55) { ocena = TL("doskonaly"); kolor = 0x60C060; }
  else if (rssi >= -67) { ocena = TL("dobry"); kolor = 0x9BE38F; }
  else if (rssi >= -75) { ocena = TL("sredni"); kolor = 0xFFD166; }
  else { ocena = TL("slaby"); kolor = 0xFF5050; }
  return esphome::str_sprintf("%.0f dBm %d%% %s", rssi, proc, ocena);
}

}  // namespace pogoda
