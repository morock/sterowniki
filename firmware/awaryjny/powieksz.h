// Powiększenie paska 320x24 z programu awaryjnego do 480x32 (ekran 3,5" 480x320): 2 punkty na 3 w poziomie, 3 na 4 w pionie.
#pragma once
#include <cstdint>

namespace kolaj {
inline uint16_t aw_srednia(uint16_t a, uint16_t b) {  // punkty RGB565 ze starszym bajtem pierwszym
  a = a << 8 | a >> 8, b = b << 8 | b >> 8;
  const uint16_t s = (a & b) + (((a ^ b) & 0xF7DE) >> 1);
  return s << 8 | s >> 8;
}
// wiersz nr y (0-31) powiększonego paska
inline void aw_powieksz(const uint16_t *pas, int y, uint16_t *cel) {
  const int g = y / 4 * 3, r = y & 3;  // środkowe dwa wiersze z czterech to średnie sąsiednich
  const uint16_t *a = pas + (g + (r > 1 ? r - 1 : 0)) * 320, *b = r == 1 || r == 2 ? a + 320 : a;
  for (int x = 0; x < 320; x += 2, cel += 3) {
    const uint16_t p = a == b ? a[x] : aw_srednia(a[x], b[x]), q = a == b ? a[x + 1] : aw_srednia(a[x + 1], b[x + 1]);
    cel[0] = p, cel[1] = aw_srednia(p, q), cel[2] = q;
  }
}
}  // namespace kolaj
