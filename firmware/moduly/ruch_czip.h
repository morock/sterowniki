// =====================================================================
//  Kompas (GY-271: HMC5883L, QMC5883L, QMC5883P) i żyroskop z przyspieszeniem (MPU6050 i zgodne) przez I2C (v0.88).
//  Sama logika, magistrala jako parametr (np. MiekkieI2C). Test: narzedzia/test_ruch.cpp. Używa go ruch.h.
//  Układ poznajemy tylko odczytem; zapis dopiero wtedy, gdy numer się zgadza (pod 0x68 bywa zegar DS3231).
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace kolaj {

enum KompasTyp : uint8_t { KP_BRAK, KP_HMC, KP_QMC, KP_QMCP };
struct Os3 {
  float x = NAN, y = NAN, z = NAN;
  float dl() const { return sqrtf(x * x + y * y + z * z); }
  float il(const Os3 &o) const { return x * o.x + y * o.y + z * o.z; }
  Os3 razy(const Os3 &o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
  Os3 plus(const Os3 &o, float k) const { return {x + o.x * k, y + o.y * k, z + o.z * k}; }
  Os3 jedn() const {
    const float d = dl();
    return {x / d, y / d, z / d};
  }
};

template<class I2C> KompasTyp kompas_poznaj(I2C &m, uint8_t adres) {
  uint16_t a = 0, b = 0;
  if (adres == 0x1E) return m.czytaj(adres, 0x0A, a) && m.czytaj(adres, 0x0B, b) && a == 0x4834 && (b & 0xFF) == 0x33 ? KP_HMC : KP_BRAK;
  if (adres == 0x0D) return m.czytaj(adres, 0x0D, a) && a >> 8 == 0xFF ? KP_QMC : KP_BRAK;
  if (adres == 0x2C) return m.czytaj(adres, 0x00, a) && a >> 8 == 0x80 ? KP_QMCP : KP_BRAK;
  return KP_BRAK;
}
inline uint8_t kompas_adres(KompasTyp t) { return t == KP_HMC ? 0x1E : t == KP_QMC ? 0x0D : 0x2C; }
template<class I2C> bool kompas_start(I2C &m, KompasTyp t) {  // pomiar ciągły ok. 10-15 razy na sekundę
  const uint8_t a = kompas_adres(t);
  if (t == KP_HMC) return m.pisz1(a, 0x00, 0x70) && m.pisz1(a, 0x01, 0x20) && m.pisz1(a, 0x02, 0x00);
  if (t == KP_QMC) return m.pisz1(a, 0x0B, 0x01) && m.pisz1(a, 0x09, 0x11);
  return m.pisz1(a, 0x29, 0x06) && m.pisz1(a, 0x0B, 0x08) && m.pisz1(a, 0x0A, 0xC1);
}
template<class I2C> bool kompas_czytaj(I2C &m, KompasTyp t, Os3 &o) {
  const uint8_t a = kompas_adres(t), r = t == KP_HMC ? 0x03 : t == KP_QMC ? 0x00 : 0x01;
  uint16_t v[3];
  for (int i = 0; i < 3; i++)
    if (!m.czytaj(a, r + 2 * i, v[i])) return false;
  auto le = [](uint16_t x) { return (float) (int16_t) (uint16_t) (x << 8 | x >> 8); };
  if (t == KP_HMC) o = {(float) (int16_t) v[0], (float) (int16_t) v[2], (float) (int16_t) v[1]};  // kolejność X, Z, Y
  else o = {le(v[0]), le(v[1]), le(v[2])};
  if (t == KP_HMC && (o.x == -4096 || o.y == -4096)) return false;  // poza zakresem
  return o.x != 0 || o.y != 0 || o.z != 0;
}

template<class I2C> bool mpu_poznaj(I2C &m, uint8_t adres) {
  uint16_t a = 0;
  if ((adres != 0x68 && adres != 0x69) || !m.czytaj(adres, 0x75, a)) return false;
  const uint8_t id = a >> 8;
  return id == 0x68 || id == 0x70 || id == 0x71 || id == 0x73 || id == 0x98;
}
template<class I2C> bool mpu_start(I2C &m, uint8_t a) {  // przyspieszenie do 4 g, obrót do 500 st./s, filtr 21 Hz
  return m.pisz1(a, 0x6B, 0x01) && m.pisz1(a, 0x1A, 0x04) && m.pisz1(a, 0x1B, 0x08) && m.pisz1(a, 0x1C, 0x08) &&
         m.pisz1(a, 0x37, 0x02);  // kompas podłączony za MPU (np. GY-87) też będzie widoczny
}
template<class I2C> bool mpu_czytaj(I2C &m, uint8_t a, Os3 &g, Os3 &obrot) {
  uint16_t v[6];
  static const uint8_t R[6] = {0x3B, 0x3D, 0x3F, 0x43, 0x45, 0x47};
  for (int i = 0; i < 6; i++)
    if (!m.czytaj(a, R[i], v[i])) return false;
  auto f = [&](int i, float d) { return (int16_t) v[i] / d; };
  g = {f(0, 8192), f(1, 8192), f(2, 8192)};
  obrot = {f(3, 65.5f), f(4, 65.5f), f(5, 65.5f)};
  return g.dl() > 0.05f;  // po starcie przez chwilę same zera
}

inline float kat360(float k) {
  k = fmodf(k, 360);
  return k < 0 ? k + 360 : k;
}
// kalibracja: pełny obrót na płasko; środek i rozpiętość obu osi usuwają wpływ metalu obok czujnika
struct KompasKal {
  float x0 = 0, y0 = 0, kx = 1, ky = 1;
  float kierunek(const Os3 &o, bool odwrocony) const {  // oś X do przodu, układ do góry; 0 = północ, 90 = wschód
    const float k = atan2f((o.y - y0) * ky, (o.x - x0) * kx) * 57.29578f;
    return kat360(odwrocony ? -k : k);
  }
};
struct KompasZbior {
  float x1 = 1e9f, x2 = -1e9f, y1 = 1e9f, y2 = -1e9f;
  int16_t px[76], py[76];  // co czwarty punkt: sprawdzian, czy obrót był pełny
  uint16_t ile = 0;
  void dodaj(const Os3 &o) {
    if (ile % 4 == 0 && ile / 4 < 76) px[ile / 4] = o.x, py[ile / 4] = o.y;
    ile++;
    x1 = std::min(x1, o.x), x2 = std::max(x2, o.x), y1 = std::min(y1, o.y), y2 = std::max(y2, o.y);
  }
  bool gotowe(KompasKal &k) const {
    const float a = (x2 - x1) / 2, b = (y2 - y1) / 2;
    if (a < 40 || b < 40 || a > b * 2.5f || b > a * 2.5f) return false;  // nie było pełnego obrotu
    k.x0 = (x1 + x2) / 2, k.y0 = (y1 + y2) / 2;
    k.kx = 1, k.ky = a / b;
    int strony = 0;
    for (int i = 0; i < std::min(76, (ile + 3) / 4); i++) strony |= 1 << ((int) (k.kierunek({(float) px[i], (float) py[i], 0}, false) / 45) & 7);
    if (__builtin_popcount(strony) >= 7) return true;
    return k = {}, false;
  }
};

// przechył względem położenia zapamiętanego jako poziom; płytka może być zamontowana dowolnie
struct Przechyl {
  Os3 dol{0, 0, 1};  // przyspieszenie ziemskie w poziomie
  uint8_t os = 0;    // przód: 0..3, co 90 stopni
  float przod = NAN, bok = NAN, gp = 0, gb = 0, obrot = 0;  // stopnie, g, st./s
  Os3 wolny;
  void osie(Os3 &p, Os3 &b) const {
    const Os3 a = fabsf(dol.x) < 0.8f ? Os3{1, 0, 0} : Os3{0, 1, 0};
    Os3 q = a.plus(dol, -a.il(dol)).jedn(), r = dol.razy(q);
    for (int i = 0; i < (os & 3); i++) {
      const Os3 t = r;
      r = {-q.x, -q.y, -q.z}, q = t;
    }
    p = q, b = r;
  }
  void dodaj(const Os3 &g, const Os3 &w, float dt) {
    const float k = std::isnan(wolny.x) ? 1 : std::min(1.0f, dt / 1.5f);  // wolna część = przechył, reszta = przeciążenie
    if (k >= 1) wolny = g;
    else wolny = {wolny.x + (g.x - wolny.x) * k, wolny.y + (g.y - wolny.y) * k, wolny.z + (g.z - wolny.z) * k};
    Os3 p, b;
    osie(p, b);
    const Os3 u = wolny.jedn();
    auto kat = [&](float s) { return atan2f(s, u.il(dol)) * 57.29578f; };
    przod = kat(u.il(p)), bok = kat(u.il(b));
    gp = g.il(p) - wolny.il(p), gb = g.il(b) - wolny.il(b);
    obrot = w.il(dol);
  }
  bool poziom() {
    if (std::isnan(wolny.x) || wolny.dl() < 0.5f) return false;
    dol = wolny.jedn();
    return true;
  }
};

}  // namespace kolaj
