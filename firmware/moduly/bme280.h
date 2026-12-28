// =====================================================================
//  BMP280 / BME280: odczyt przez I2C i przeliczenia z karty katalogowej Bosch.
//  Sama logika (magistrala jako parametr, np. MiekkieI2C). Test: narzedzia/test_bme280.cpp
//  Jeszcze nigdzie nie dolaczony do programu i niesprawdzony na plytce.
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

template<class I2C> class Bme280 {
 public:
  bool bme = false;  // true = BME280 (z wilgotnoscia)

  // rozpoznaje uklad i wczytuje kalibracje; false = to nie BMP280 / BME280 albo brak odpowiedzi
  bool start(I2C &m, uint8_t adres) {
    adres_ = adres;
    uint16_t v = 0;
    if (!m.czytaj(adres, 0xD0, v)) return false;
    const uint8_t id = v >> 8;
    if (id != 0x58 && id != 0x60) return false;
    bme = id == 0x60;
    uint16_t r[12];
    for (int i = 0; i < 12; i++) {
      if (!m.czytaj(adres, 0x88 + 2 * i, v)) return false;
      r[i] = (uint16_t) (v << 8 | v >> 8);  // w ukladzie mlodszy bajt pierwszy
    }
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
    // zapis to para (rejestr, wartosc); trzeci bajt to sam adres rejestru, uklad go pomija
    if (bme && !m.pisz(adres_, 0xF2, 0x01F2)) return false;
    return m.pisz(adres_, 0xF4, 0x25F4);
  }

  bool odczytaj(I2C &m, BmeOdczyt &o) {
    uint16_t a = 0, b = 0, c = 0, d = 0;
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
};

}  // namespace kolaj
