// Test ekranu płytki ESP32-2432S028 (CYD 2,8"), gdy obraz jest biały.
// Bez LVGL i bez sprzętowego SPI: powolne sterowanie pinami, więc działa też przy słabym styku.
#pragma once
#include "ekran.h"

namespace test {
static const gpio_num_t CLK = GPIO_NUM_14, MOSI = GPIO_NUM_13, MISO = GPIO_NUM_12, CS = GPIO_NUM_15, DC = GPIO_NUM_2;
static const gpio_num_t BL[2] = {GPIO_NUM_21, GPIO_NUM_27};  // podświetlenie: 27 w odmianach 2432S024 / S032

inline void bajt(uint8_t b) {
  for (int i = 7; i >= 0; i--) {
    gpio_set_level(MOSI, (b >> i) & 1);
    gpio_set_level(CLK, 1);
    gpio_set_level(CLK, 0);
  }
}
inline void komenda(uint8_t c, const uint8_t *d = nullptr, int n = 0) {
  gpio_set_level(CS, 0);
  gpio_set_level(DC, 0);
  bajt(c);
  gpio_set_level(DC, 1);
  while (n-- > 0) bajt(*d++);
  gpio_set_level(CS, 1);
}
inline uint32_t czytaj(uint8_t c) {  // rejestr 8-bitowy, z zapasem na takty puste
  gpio_set_level(CS, 0);
  gpio_set_level(DC, 0);
  bajt(c);
  gpio_set_level(DC, 1);
  uint32_t w = 0;
  for (int i = 0; i < 32; i++) {
    esphome::delayMicroseconds(2);
    gpio_set_level(CLK, 1);
    w = w << 1 | (gpio_get_level(MISO) ? 1 : 0);
    esphome::delayMicroseconds(2);
    gpio_set_level(CLK, 0);
  }
  gpio_set_level(CS, 1);
  return w;
}
inline void podswietlenie(bool wl) {
  for (gpio_num_t p : BL) gpio_set_level(p, wl);
}
inline void start(const uint8_t *t, size_t n) {
  for (size_t i = 0; i + 1 < n;) {
    if (t[i + 1] == 255) {
      esphome::delay(t[i] < 120 ? 120 : t[i]);
      i += 2;
    } else {
      komenda(t[i], t + i + 2, t[i + 1]);
      i += 2 + t[i + 1];
    }
  }
}
inline void maluj(uint16_t kolor) {
  static const uint8_t K[4] = {0, 0, 0, 239}, W[4] = {0, 0, 1, 63};
  komenda(0x2A, K, 4);
  komenda(0x2B, W, 4);
  komenda(0x2C);
  gpio_set_level(CS, 0);
  for (int y = 0; y < 320; y++) {
    for (int x = 0; x < 240; x++) bajt(kolor >> 8), bajt(kolor & 255);
    if (y % 16 == 0) esphome::App.feed_wdt();
  }
  gpio_set_level(CS, 1);
}
inline void przygotuj() {
  for (gpio_num_t p : {CLK, MOSI, CS, DC, BL[0], BL[1]}) {
    gpio_reset_pin(p);
    gpio_set_direction(p, GPIO_MODE_OUTPUT);
  }
  gpio_reset_pin(MISO);
  gpio_set_direction(MISO, GPIO_MODE_INPUT);
  gpio_set_level(CS, 1);
}
// jeden krok co wywołanie: 3 sterowniki x (start + 3 kolory)
inline void krok() {
  static int k = 0;
  static const char *const N[] = {"CZERWONY", "ZIELONY", "NIEBIESKI"};
  static const uint16_t C[] = {0xF800, 0x07E0, 0x001F};
  const int ster = 1 + k / 4 % 3, faza = k % 4;
  k++;
  if (faza == 0) {
    ESP_LOGI("test", "=== %s: ekran mrugnie %d razy", pogoda::EK_TXT[ster], ster);
    for (int i = 0; i < ster; i++) {
      podswietlenie(false);
      esphome::delay(250);
      podswietlenie(true);
      esphome::delay(250);
    }
    start(pogoda::EK_SZABLON[ster].init, pogoda::EK_SZABLON[ster].dlugosc);
    const uint32_t id = czytaj(0x04), tryb = czytaj(0x0A), kol = czytaj(0x0C), diag = czytaj(0x0F);
    ESP_LOGI("test", "odczyt: 04=%08X 0A=%08X 0C=%08X 0F=%08X", (unsigned) id, (unsigned) tryb, (unsigned) kol, (unsigned) diag);
    return;
  }
  maluj(C[faza - 1]);
  ESP_LOGI("test", "%s: teraz %s", pogoda::EK_TXT[ster], N[faza - 1]);
}
}  // namespace test
