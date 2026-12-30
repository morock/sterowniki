// Test odczytu BMP280 / BME280 (firmware/moduly/bme280.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_bme280 narzedzia/test_bme280.cpp && ./test_bme280
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../firmware/moduly/bme280.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
// udawany uklad: rejestry w pamieci
struct Szyna {
  uint8_t r[256] = {};
  bool jest = true;
  bool czytaj(uint8_t, uint8_t a, uint16_t &v) {
    v = puste && a >= 0x88 && a < 0xA0 ? 0 : (uint16_t) (r[a] << 8 | r[(uint8_t) (a + 1)]);
    return jest;
  }
  int puste = 0;  // v0.89: tyle razy po resecie kalibracja jest jeszcze pusta
  bool bez_ack = false;
  void czekaj(int) { if (puste) puste--; }
  bool pisz1(uint8_t, uint8_t a, uint8_t v) {
    if (a == 0xE0 && bez_ack) return false;
    if (a == 0xF4 && r[0xD0] == 0x55) r[0xF6] = v == 0x2E ? 27898 >> 8 : ap180 >> 16, r[0xF7] = v == 0x2E ? 27898 & 0xFF : ap180 >> 8 & 0xFF, r[0xF8] = ap180 & 0xFF;
    else r[a] = v;
    return jest;
  }
  int ap180 = 0;
  bool pisz(uint8_t, uint8_t a, uint16_t v) {
    r[a] = v >> 8;
    return jest;
  }
  void le(uint8_t a, int v) { r[a] = v & 0xFF, r[a + 1] = (v >> 8) & 0xFF; }
};
int main() {
  // przyklad z karty katalogowej BMP280: 25,08 st. i 1006,53 hPa
  Szyna s;
  const int kal[12] = {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
  for (int i = 0; i < 12; i++) s.le(0x88 + 2 * i, kal[i]);
  s.r[0xD0] = 0x58;
  Bme280<Szyna> b;
  sprawdz(b.start(s, 0x76) && !b.bme, "rozpoznaje BMP280");
  sprawdz(b.mierz(s) && s.r[0xF4] == 0x25, "zleca pomiar");
  const int32_t ap = 415148, at = 519888;
  s.r[0xF7] = (uint8_t) (ap >> 12), s.r[0xF8] = (uint8_t) (ap >> 4), s.r[0xF9] = (uint8_t) (ap << 4);
  s.r[0xFA] = (uint8_t) (at >> 12), s.r[0xFB] = (uint8_t) (at >> 4), s.r[0xFC] = (uint8_t) (at << 4);
  BmeOdczyt o;
  sprawdz(b.odczytaj(s, o), "odczyt");
  sprawdz(fabsf(o.temp - 25.08f) < 0.01f, "temperatura 25,08");
  sprawdz(fabsf(o.hpa - 1006.53f) < 0.02f, "cisnienie 1006,53");
  sprawdz(std::isnan(o.wilg), "BMP280 bez wilgotnosci");
  s.r[0xD0] = 0x60;
  sprawdz(b.start(s, 0x76) && b.bme, "rozpoznaje BME280");
  s.r[0xD0] = 0x61;
  sprawdz(!b.start(s, 0x76), "inny uklad odrzucony");
  sprawdz(b.id == 0x61 && !strcmp(b.powod, "nieznany uklad"), "powod i numer odrzuconego");
  s.r[0xD0] = 0x57, s.puste = 3, s.bez_ack = true;
  sprawdz(b.start(s, 0x76) && !b.bme && !strcmp(b.nazwa(), "BMP280"), "zamiennik 0x57: reset bez potwierdzenia, kalibracja z opoznieniem");
  s.puste = 99;
  sprawdz(!b.start(s, 0x76) && strstr(b.powod, "kalibracja"), "stale pusta kalibracja odrzucona");
  s.puste = 0;
  {  // BMP180: przyklad z karty katalogowej (15,0 st., 699,64 hPa przy oss = 0)
    const int k[11] = {408, -72, -14383, 32741, 32757, 23153, 6190, 4, -32768, -8711, 2868};
    uint16_t r[11];
    for (int i = 0; i < 11; i++) r[i] = (uint16_t) k[i];
    o = bmp180_przelicz(r, 27898, 23843, 0);
    sprawdz(fabsf(o.temp - 15.0f) < 0.01f && fabsf(o.hpa - 699.64f) < 0.01f, "BMP180: przyklad z karty");
    Szyna t;
    for (int i = 0; i < 11; i++) t.r[0xAA + 2 * i] = r[i] >> 8, t.r[0xAB + 2 * i] = r[i] & 0xFF;
    t.r[0xD0] = 0x55, t.ap180 = 23843 << 8;
    Bme280<Szyna> c;
    sprawdz(c.start(t, 0x77) && c.stary && !strcmp(c.nazwa(), "BMP180"), "rozpoznaje BMP180");
    sprawdz(c.mierz(t) && c.odczytaj(t, o) && fabsf(o.temp - 15.0f) < 0.01f && fabsf(o.hpa - 699.64f) < 0.6f, "BMP180: pomiar w dwoch krokach");
    t.r[0xAA] = t.r[0xAB] = 0xFF;
    sprawdz(!c.start(t, 0x77), "BMP180 z pusta kalibracja odrzucony");
  }
  s.jest = false;
  sprawdz(!b.odczytaj(s, o), "brak odpowiedzi = blad");
  return 0;
}
