// Test startu ekranu CYD 2,8" na oko: każdy sposób uruchomienia pokazuje swoją cyfrę (żółta na granatowym,
// podkreślona od dołu). Przy złym sposobie ekran zostaje biały i cyfry nie widać.
#pragma once
#include "test_ekranu.h"

namespace test {
struct Start {
  uint8_t ster;  // 1 = ST7789, 2 = ILI9341, 3 = ILI9342
  bool dlugie;   // pauzy po 120 ms zamiast jak w programie
  bool io27;
};
static const Start STARTY[9] = {{1, false, false}, {1, true, false}, {1, false, true}, {1, true, true}, {2, false, false},
                                {2, true, false},  {2, false, true}, {2, true, true},  {3, true, true}};

inline bool cyfra_punkt(int c, int x, int y) {  // siedem segmentów, 240x320
  static const uint8_t S[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
  const uint8_t s = S[c];
  if (y >= 285 && y < 300) return x >= 50 && x < 190;  // podkreślenie = dół
  const bool sr = x >= 65 && x < 175, lewo = x >= 50 && x < 75, prawo = x >= 165 && x < 190;
  const bool gora = y >= 35 && y < 140, dol = y >= 140 && y < 245;
  return ((s & 1) && sr && y >= 30 && y < 55) || ((s & 2) && prawo && gora) || ((s & 4) && prawo && dol) ||
         ((s & 8) && sr && y >= 225 && y < 250) || ((s & 16) && lewo && dol) || ((s & 32) && lewo && gora) ||
         ((s & 64) && sr && y >= 128 && y < 153);
}
inline void pokaz() {
  static int nr = 0;
  const Start &p = STARTY[nr % 9];
  // uśpienie rozładowuje napięcia ekranu, żeby poprzednia próba nie pomagała następnej
  komenda(0x28);
  komenda(0x10);
  esphome::delay(500);
  gpio_set_level(BL[0], 1);
  gpio_set_level(BL[1], p.io27);
  const uint32_t gotowy = esphome::millis() + 120;
  const uint8_t *t = pogoda::EK_SZABLON[p.ster].init;
  const size_t n = pogoda::EK_SZABLON[p.ster].dlugosc;
  for (size_t i = 0; i + 1 < n;) {
    const uint8_t c = t[i], x = t[i + 1];
    i += 2;
    if (x == 255) {
      const int zost = (int) (gotowy - esphome::millis());
      esphome::delay(p.dlugie ? 120 : c ? c : zost > 0 ? zost : 0);
    } else {
      komenda(c, t + i, x);
      i += x;
    }
  }
  static const uint8_t K[4] = {0, 0, 0, 239}, W[4] = {0, 0, 1, 63}, ZERO = 0;
  komenda(0x36, &ZERO, 1);
  komenda(0x2A, K, 4);
  komenda(0x2B, W, 4);
  komenda(0x2C);
  gpio_set_level(CS, 0);
  for (int y = 0; y < 320; y++) {
    for (int x = 0; x < 240; x++) {
      const uint16_t k = cyfra_punkt(nr % 9 + 1, x, y) ? 0xFFE0 : 0x0010;
      bajt(k >> 8), bajt(k & 255);
    }
    if (y % 16 == 0) esphome::App.feed_wdt();
  }
  gpio_set_level(CS, 1);
  ESP_LOGI("test", "CYFRA %d: %s, pauzy %s, IO27=%d, 0A=%02X", nr % 9 + 1, pogoda::EK_TXT[p.ster],
           p.dlugie ? "dlugie" : "jak w programie", p.io27, (unsigned) (czytaj(0x0A) >> 24));
  nr++;
}
}  // namespace test
