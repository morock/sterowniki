// Diagnostyka białego ekranu w zwykłym programie: po narysowaniu ekranu przejmuje piny SPI i powoli czyta
// rejestry i kilka punktów z pamięci ekranu. Potem ekran stoi, a po 10 s moduł się restartuje.
// Kolejne starty mierzą w innej chwili: zaraz po narysowaniu, po 10 s, po 40 s.
#pragma once
#include "esp_attr.h"
#include "test_ekranu.h"

namespace test {
static RTC_NOINIT_ATTR uint32_t faza_magic, faza;

inline int moja_faza() {
  static int f = -1;
  if (f < 0) {
    if (faza_magic != 0x54455354) faza_magic = 0x54455354, faza = 0;
    f = faza++ % 3;
  }
  return f;
}
inline void zmierz(const char *kiedy) {
  for (gpio_num_t q : {CLK, MOSI, CS, DC}) {
    gpio_set_level(q, q == CS || q == DC);
    gpio_reset_pin(q);
    gpio_set_direction(q, GPIO_MODE_OUTPUT);
    gpio_set_level(q, q == CS || q == DC);
  }
  gpio_reset_pin(MISO);
  gpio_set_direction(MISO, GPIO_MODE_INPUT);
  const uint32_t a = czytaj(0x0A) >> 24, b = czytaj(0x0B) >> 24, c = czytaj(0x0C) >> 24, d = czytaj(0x0D) >> 24;
  std::string t;
  const uint8_t zero = 0;
  komenda(0x36, &zero, 1);
  for (int i = 0; i < 12; i++) {
    const int x = 8 + 18 * i, y = 6 + 27 * i;
    const uint8_t k[4] = {0, (uint8_t) x, 0, (uint8_t) (x + 7)}, w[4] = {(uint8_t) (y >> 8), (uint8_t) y, (uint8_t) (y >> 8), (uint8_t) y};
    komenda(0x2A, k, 4);
    komenda(0x2B, w, 4);
    t += esphome::str_sprintf(" %06X", (unsigned) (czytaj(0x2E) & 0xFFFFFF));
  }
  // 0A: 9C = dziala, 08 = ekran po resecie (uspiony, wylaczony); 0B = uklad, 0C = format, 0D = tryb (20 = odwrocone kolory)
  ESP_LOGE("test", "PROGRAM %s: 0A=%02X 0B=%02X 0C=%02X 0D=%02X punkty:%s", kiedy, (unsigned) a, (unsigned) b, (unsigned) c,
           (unsigned) d, t.c_str());
}
inline bool zmierzone = false;
inline void po_starcie() {
  if (moja_faza() == 0) zmierz("zaraz po narysowaniu"), zmierzone = true;
}
inline void co_sekunde() {  // true = pora
  static int s = 0, od = 0;
  s++;
  if (!zmierzone && moja_faza() == 1 && s >= 10) zmierz("po 10 s"), zmierzone = true;
  if (!zmierzone && moja_faza() == 2 && s >= 40) zmierz("po 40 s"), zmierzone = true;
  if (zmierzone && ++od >= 10) esphome::App.safe_reboot();
}
}  // namespace test
