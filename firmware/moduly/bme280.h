// =====================================================================
//  BMP280 / BME280 / BMP180: odczyt przez I2C i przeliczenia z karty katalogowej Bosch.
//  Sama logika (magistrala jako parametr, np. MiekkieI2C). Test: narzedzia/test_bme280.cpp
//  Uzywa go czujnik_bme.h.
// =====================================================================
#pragma once
#include <cmath>
#include <cstdint>

namespace kolaj {

struct BmeKal {
  uint16_t t1;
  int16_t t2, t3;
  uint16_t p1;
  int16_t p2, p3, p4, p5, p6, p7, p8, p9;
  uint8_t h1, h3;
  int16_t h2, h4, h5;
  int8_t h6;
};

struct BmeOdczyt {
  float temp = NAN, hpa = NAN, wilg = NAN;  // wilg tylko BME280
};

inline BmeOdczyt bme_przelicz(const BmeKal &k, bool wilgotnosc, int32_t at, int32_t ap, int32_t ah) {
  BmeOdczyt o;
  double a = (at / 16384.0 - k.t1 / 1024.0) * k.t2;
  double b = at / 131072.0 - k.t1 / 8192.0;
  const double fine = a + b * b * k.t3;
  o.temp = fine / 5120.0;
  a = fine / 2.0 - 64000.0;
  b = a * a * k.p6 / 32768.0 + a * k.p5 * 2.0;
  b = b / 4.0 + k.p4 * 65536.0;
  a = (k.p3 * a * a / 524288.0 + k.p2 * a) / 524288.0;
  a = (1.0 + a / 32768.0) * k.p1;
  if (a != 0) {
    double p = (1048576.0 - ap - b / 4096.0) * 6250.0 / a;
    p += (k.p9 * p * p / 2147483648.0 + p * k.p8 / 32768.0 + k.p7) / 16.0;
    o.hpa = p / 100.0;
  }
  if (wilgotnosc) {
    double h = fine - 76800.0;
    h = (ah - (k.h4 * 64.0 + k.h5 / 16384.0 * h)) *
        (k.h2 / 65536.0 * (1.0 + k.h6 / 67108864.0 * h * (1.0 + k.h3 / 67108864.0 * h)));
    h *= 1.0 - k.h1 * h / 524288.0;
    o.wilg = h < 0 ? 0 : h > 100 ? 100 : h;
  }
  return o;
}

// BMP180: r = kalibracja z rejestrow 0xAA..0xBF (AC1..AC6, B1, B2, MB, MC, MD), ut i up (oss = 3, 19 bitow) z pomiaru
inline BmeOdczyt bmp180_przelicz(const uint16_t *r, int32_t ut, int32_t up, int oss) {
  auto s = [r](int i) { return (int32_t) (int16_t) r[i]; };
  BmeOdczyt o;
  int32_t x1 = (ut - (int32_t) r[5]) * (int32_t) r[4] >> 15;
  if (x1 + s(10) == 0) return o;
  int32_t x2 = s(9) * 2048 / (x1 + s(10));
  const int32_t b5 = x1 + x2, b6 = b5 - 4000;
  o.temp = (b5 + 8 >> 4) / 10.0f;
  x1 = s(7) * (b6 * b6 >> 12) >> 11;
  x2 = s(1) * b6 >> 11;
  const int32_t b3 = ((s(0) * 4 + x1 + x2) * (1 << oss) + 2) / 4;
  x1 = s(2) * b6 >> 13;
  x2 = s(6) * (b6 * b6 >> 12) >> 16;
  const uint32_t b4 = (uint32_t) r[3] * (uint32_t) ((x1 + x2 + 2 >> 2) + 32768) >> 15;
  const uint32_t b7 = (uint32_t) (up - b3) * (50000u >> oss);
  if (!b4) return o;
  int32_t p = b7 < 0x80000000u ? b7 * 2 / b4 : b7 / b4 * 2;
  x1 = (p >> 8) * (p >> 8);
  x1 = x1 * 3038 >> 16;
  x2 = -7357 * p >> 16;
  o.hpa = (p + (x1 + x2 + 3791 >> 4)) / 100.0f;
  return o;
}

template<class I2C> class Bme280 {
 public:
  bool bme = false;     // true = BME280 (z wilgotnoscia)
  bool stary = false;   // true = BMP180
  const char *powod = nullptr;  // v0.89: dlaczego start() odrzucil uklad
  uint8_t id = 0;
  const char *nazwa() const { return stary ? "BMP180" : bme ? "BME280" : "BMP280"; }

  static bool znany(uint8_t x) { return x == 0x55 || (x >= 0x56 && x <= 0x58) || x == 0x60; }  // 0x56 i 0x57: wczesne BMP280

  // rozpoznaje uklad i wczytuje kalibracje; false = to nie BMP280 / BME280 albo brak odpowiedzi
  bool start(I2C &m, uint8_t adres) {
    adres_ = adres, id = 0;
    uint16_t v = 0;
    powod = "zglasza sie, ale nie daje sie odczytac";
    if (!m.czytaj(adres, 0xD0, v)) return false;
    id = v >> 8;
    powod = "nieznany uklad";
    if (!znany(id)) return false;
    powod = "pusta kalibracja (uszkodzony albo slaby styk)";
    bme = id == 0x60, stary = id == 0x55;
    if (stary) {
      for (int i = 0; i < 11; i++)
        if (!m.czytaj(adres, 0xAA + 2 * i, r180_[i]) || r180_[i] == 0 || r180_[i] == 0xFFFF) return false;
      return true;
    }
    // reset: po luznym przewodzie albo skoku zasilania uklad potrafi trzymac zla kalibracje i zle ustawienia
    // (niektore zamienniki nie potwierdzaja rozkazu resetu i dluzej wczytuja kalibracje, stad kilka prob)
    m.pisz1(adres, 0xE0, 0xB6);
    uint16_t r[12];
    bool ok = false;
    for (int proba = 0; proba < 4 && !ok; proba++) {
      m.czekaj(5);
      ok = true;
      for (int i = 0; i < 12 && ok; i++) {
        ok = m.czytaj(adres, 0x88 + 2 * i, v);
        r[i] = (uint16_t) (v << 8 | v >> 8);  // w ukladzie mlodszy bajt pierwszy
      }
      ok = ok && r[0] && r[0] != 0xFFFF && r[3] && r[3] != 0xFFFF;
    }
    if (!ok) return false;
    k_ = {r[0], (int16_t) r[1], (int16_t) r[2], r[3], (int16_t) r[4], (int16_t) r[5], (int16_t) r[6],
          (int16_t) r[7], (int16_t) r[8], (int16_t) r[9], (int16_t) r[10], (int16_t) r[11], 0, 0, 0, 0, 0, 0};
    if (bme) {
      uint16_t a = 0, b = 0, c = 0, d = 0, e = 0;
      if (!m.czytaj(adres, 0xA1, a) || !m.czytaj(adres, 0xE1, b) || !m.czytaj(adres, 0xE3, c) ||
          !m.czytaj(adres, 0xE5, d) || !m.czytaj(adres, 0xE7, e)) return false;
      const uint8_t e4 = c & 0xFF, e5 = d >> 8, e6 = d & 0xFF;
      k_.h1 = a >> 8;
      k_.h2 = (int16_t) (b << 8 | b >> 8);
      k_.h3 = c >> 8;
      k_.h4 = (int16_t) ((int8_t) e4 * 16 + (e5 & 0x0F));
      k_.h5 = (int16_t) ((int8_t) e6 * 16 + (e5 >> 4));
      k_.h6 = (int8_t) (e >> 8);
    }
    return true;
  }

  // zleca jeden pomiar (tryb forced); wynik czytac po ok. 15 ms
  bool mierz(I2C &m) {
    if (stary) {  // najpierw temperatura (4,5 ms), potem cisnienie (25,5 ms)
      uint16_t a = 0;
      if (!m.pisz1(adres_, 0xF4, 0x2E)) return false;
      m.czekaj(6);
      if (!m.czytaj(adres_, 0xF6, a)) return false;
      ut_ = a;
      return m.pisz1(adres_, 0xF4, 0x34 | 3 << 6);
    }
    // zapis to para (rejestr, wartosc); trzeci bajt to sam adres rejestru, uklad go pomija
    if (bme && !m.pisz(adres_, 0xF2, 0x01F2)) return false;
    return m.pisz(adres_, 0xF4, 0x25F4);
  }

  bool odczytaj(I2C &m, BmeOdczyt &o) {
    uint16_t a = 0, b = 0, c = 0, d = 0;
    if (stary) {
      if (!m.czytaj(adres_, 0xF6, a) || !m.czytaj(adres_, 0xF8, b)) return false;
      o = bmp180_przelicz(r180_, ut_, ((int32_t) a << 8 | b >> 8) >> 5, 3);
      return true;
    }
    if (!m.czytaj(adres_, 0xF7, a) || !m.czytaj(adres_, 0xF9, b) || !m.czytaj(adres_, 0xFB, c)) return false;
    if (bme && !m.czytaj(adres_, 0xFD, d)) return false;
    const int32_t ap = (int32_t) a << 4 | b >> 12;
    const int32_t at = (int32_t) (b & 0xFF) << 12 | c >> 4;
    if (at == 0x80000) return false;  // pomiaru jeszcze nie bylo
    o = bme_przelicz(k_, bme, at, ap, d);
    return true;
  }

 private:
  uint8_t adres_ = 0x76;
  BmeKal k_{};
  uint16_t r180_[11] = {};
  int32_t ut_ = 0;
};

}  // namespace kolaj
