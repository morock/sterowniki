// Test kompasu i żyroskopu (firmware/moduly/ruch_czip.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_ruch narzedzia/test_ruch.cpp && ./test_ruch
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../firmware/moduly/ruch_czip.h"
using namespace kolaj;
static int nr = 0;
static void spr(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
struct Szyna {
  uint8_t adres, r[256] = {};
  int zapisow = 0;
  bool czytaj(uint8_t x, uint8_t a, uint16_t &v) { return v = r[a] << 8 | r[(uint8_t) (a + 1)], x == adres; }
  bool pisz1(uint8_t x, uint8_t a, uint8_t v) { return zapisow++, x == adres && (r[a] = v, true); }
  void be(uint8_t a, int v) { r[a] = v >> 8 & 0xFF, r[a + 1] = v & 0xFF; }
  void le(uint8_t a, int v) { r[a + 1] = v >> 8 & 0xFF, r[a] = v & 0xFF; }
};
static bool blisko(float a, float b, float e = 0.6f) { return fabsf(a - b) < e; }
int main() {
  Szyna h{0x1E}, q{0x0D}, p{0x2C}, g{0x68}, zegar{0x68};
  Os3 o, w;
  memcpy(h.r + 10, "H43", 3), h.be(3, 100), h.be(5, -300), h.be(7, 200);
  spr(kompas_poznaj(h, 0x1E) == KP_HMC && kompas_start(h, KP_HMC) && kompas_czytaj(h, KP_HMC, o) && o.x == 100 && o.y == 200 && o.z == -300, "HMC5883L, kolejnosc X Z Y");
  q.r[13] = 0xFF, q.le(0, 100), q.le(2, -200), q.le(4, 300);
  spr(kompas_poznaj(q, 0x0D) == KP_QMC && kompas_start(q, KP_QMC) && kompas_czytaj(q, KP_QMC, o) && o.x == 100 && o.y == -200 && o.z == 300, "QMC5883L");
  p.r[0] = 0x80, p.le(1, 5), p.le(3, -6), p.le(5, 7);
  spr(kompas_poznaj(p, 0x2C) == KP_QMCP && kompas_start(p, KP_QMCP) && kompas_czytaj(p, KP_QMCP, o) && o.x == 5 && o.y == -6, "QMC5883P");
  spr(!kompas_poznaj(zegar, 0x68) && !mpu_poznaj(zegar, 0x68) && !zegar.zapisow, "zegar DS3231 nietykany");
  g.r[0x75] = 0x68, g.be(0x3F, 8192), g.be(0x47, 655);
  spr(mpu_poznaj(g, 0x68) && mpu_start(g, 0x68) && mpu_czytaj(g, 0x68, o, w) && o.z == 1 && blisko(w.z, 10, 0.01f), "MPU6050: 1 g, 10 st./s");
  // kompas z przesunięciem i spłaszczeniem: pełny obrót co 10 stopni
  KompasZbior z;
  KompasKal k;
  auto pole = [](float kat) { return Os3{300 + 500 * cosf(kat / 57.29578f), -150 + 400 * sinf(kat / 57.29578f), -600}; };
  for (int i = 0; i < 12; i++) z.dodaj(pole(i * 5));
  spr(!z.gotowe(k), "czesc obrotu to za malo");
  for (int i = 0; i < 36; i++) z.dodaj(pole(i * 10));
  spr(z.gotowe(k), "pelny obrot");
  bool ok = true;
  for (int i = 0; i < 360; i += 7) {
    const float r = fabsf(k.kierunek(pole(i), false) - i), r2 = fabsf(k.kierunek(pole(i), true) - kat360(-i));
    ok &= std::min(r, 360 - r) < 2 && std::min(r2, 360 - r2) < 2;
  }
  spr(ok, "kierunek po kalibracji, takze odwrocony");
  // przechył: płytka stoi pionowo, potem poziomem jest to położenie
  Przechyl t;
  auto ust = [&](Os3 a) { for (int i = 0; i < 40; i++) t.dodaj(a, {0, 0, 0}, 0.2f); };
  spr(!t.poziom(), "bez odczytu nie ma poziomu");
  ust({0, 1, 0});
  spr(t.poziom() && (ust({0, 1, 0}), blisko(t.przod, 0) && blisko(t.bok, 0)), "dowolny montaz: poziom");
  ust({0, cosf(0.3491f), sinf(0.3491f)});
  spr(blisko(hypotf(t.przod, t.bok), 20) && blisko(fabsf(t.gp) + fabsf(t.gb), 0, 0.01f), "przechyl 20 stopni, bez przeciazenia");
  const float a = t.przod, b = t.bok;
  t.os = 1, ust({0, cosf(0.3491f), sinf(0.3491f)});
  spr(blisko(fabsf(t.przod), fabsf(b)) && blisko(fabsf(t.bok), fabsf(a)), "obrot przodu o 90 stopni");
  ust({0, 1, 0}), t.dodaj({0.4f, 1, 0}, {0, 0, 0}, 0.2f);
  spr(hypotf(t.gp, t.gb) > 0.3f, "hamowanie widac jako przeciazenie");
  puts("Wszystko dobrze");
}
