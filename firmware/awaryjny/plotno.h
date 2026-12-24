// Rysowanie programu awaryjnego: pasek 320x24 punktów w RAM, ekran powstaje w dziesięciu kawałkach.
#pragma once
#include <algorithm>
#include <cstring>
#include <string>
#include "czcionki.h"

namespace kolaj {
struct Plotno {
  static constexpr int W = 320, H = 240, PAS = 24;
  uint16_t *p = nullptr;  // W * PAS punktów RGB565, starszy bajt pierwszy
  int y0 = 0;

  static uint16_t kolor565(uint32_t c) {
    const uint16_t k = (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x1F);
    return k << 8 | k >> 8;
  }
  void prostokat(int x, int y, int w, int h, uint32_t c) {
    const uint16_t k = kolor565(c);
    const int x1 = std::max(x, 0), x2 = std::min(x + w, W);
    for (int j = std::max(y, y0); j < std::min(y + h, y0 + PAS); j++)
      for (int i = x1; i < x2; i++) p[(j - y0) * W + i] = k;
  }
  static uint32_t nastepny(const char *&s) {  // UTF-8, wystarczą znaki do dwóch bajtów
    const uint8_t a = *s++;
    if ((a & 0xE0) == 0xC0 && (*s & 0xC0) == 0x80) return (a & 0x1F) << 6 | (*s++ & 0x3F);
    return a;
  }
  static const AwZnak *znak(const AwCzcionka &f, uint32_t kod) {
    for (int i = kod < 127 && kod >= 32 ? kod - 32 : 95; i < f.ile; i++)
      if (f.znaki[i].kod == kod) return &f.znaki[i];
    return &f.znaki['?' - 32];
  }
  static int szerokosc(const std::string &t, bool duzy) {
    int w = 0;
    for (const char *s = t.c_str(); *s;) w += znak(duzy ? AW_DUZA : AW_MALA, nastepny(s))->dalej;
    return w;
  }
  // srodek: x to środek napisu
  void napis(int x, int y, bool duzy, uint32_t c, const std::string &t, bool srodek) {
    if (y >= y0 + PAS || y + 30 < y0) return;
    const AwCzcionka &f = duzy ? AW_DUZA : AW_MALA;
    if (srodek) x -= szerokosc(t, duzy) / 2;
    for (const char *s = t.c_str(); *s;) {
      const AwZnak *z = znak(f, nastepny(s));
      const uint8_t *d = f.dane + z->od;
      for (int j = 0; j < z->h; j++) {
        const int yy = y + z->y + j;
        if (yy < y0 || yy >= y0 + PAS) continue;
        for (int i = 0; i < z->w; i++) {
          const int xx = x + z->x + i, n = j * z->w + i, a = n & 1 ? d[n / 2] & 15 : d[n / 2] >> 4;
          if (a && xx >= 0 && xx < W) miesz_(p[(yy - y0) * W + xx], c, a);
        }
      }
      x += z->dalej;
    }
  }

 private:
  static void miesz_(uint16_t &q, uint32_t c, int a) {
    const uint16_t s = q << 8 | q >> 8;
    const int r = (s >> 11) << 3, g = (s >> 5 & 63) << 2, b = (s & 31) << 3;
    const int R = c >> 16 & 255, G = c >> 8 & 255, B = c & 255;
    q = kolor565((uint32_t) (r + (R - r) * a / 15) << 16 | (uint32_t) (g + (G - g) * a / 15) << 8 | (uint32_t) (b + (B - b) * a / 15));
  }
};
}  // namespace kolaj
