// Test dwóch kompasów na jednych przewodach (firmware/moduly/ruch.h) na udawanej magistrali, na komputerze:
//   for p in czujnik_bme ruch; do sed '/#include "/d' firmware/moduly/$p.h > /tmp/${p}_bez.h; done
//   g++ -std=c++20 -I/tmp -o /tmp/test_kompasy narzedzia/test_kompasy.cpp && /tmp/test_kompasy
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <map>
#include <string>
#define Z_BME
#define TL(x) (x)
typedef int nvs_handle_t;
typedef int esp_err_t;
enum { ESP_OK = 0, NVS_READONLY = 0, NVS_READWRITE = 1 };
static std::map<std::string, std::string> pam;
static int nvs_get_blob(int, const char *k, void *d, size_t *r) {
  std::string &nvs = pam[k];
  if (nvs.empty()) return 1;
  *r = nvs.size();
  memcpy(d, nvs.data(), nvs.size());
  return 0;
}
static int nvs_set_blob(int, const char *k, const void *d, size_t r) { return pam[k].assign((const char *) d, r), 0; }
static int nvs_commit(int) { return 0; }
static void nvs_close(int) {}
namespace esphome {
static uint32_t ms = 0;
static uint32_t millis() { return ms; }
static std::string str_sprintf(const char *f, ...) {
  char b[200];
  va_list a;
  va_start(a, f), vsnprintf(b, sizeof(b), f, a), va_end(a);
  return b;
}
}
namespace pogoda {
enum { K_OK, K_UWAGA };
enum TrybPinu { PIN_SZUKAM, PIN_DHT, PIN_DS };
struct {
  int otworz(const char *, int, int *) { return 0; }
} pamiec;
struct Cz {
  TrybPinu t[2] = {};
  bool z[2] = {}, g[2] = {};
  int bme = -1;
  int io(int p) { return p ? 27 : 22; }
  TrybPinu tryb(int p) { return t[p]; }
  bool zajety(int p) { return z[p]; }
  bool gps(int p) { return g[p]; }
  bool nasluch(int p) { return g[p]; }
  void zajmij(int p) { z[p] = true, t[p] = PIN_SZUKAM; }
  void oddaj(int p) { z[p] = false; }
} czujniki;
}
namespace kolaj {
struct {
  bool wl = false, adc = false;
  int sda = 23, scl = 19;
  bool jest() { return wl; }
  bool miernik() { return wl; }
  bool (*wspolny)(int) = nullptr;
} bateria;
struct {
  void log(int, const std::string &t) { printf("      dziennik: %s\n", t.c_str()); }
} koc;
struct WykDni {
  WykDni(const char *, bool) {}
  int punktow = 0, ost = 0;
  void ustal(time_t, uint32_t) {}
  void dodaj(int16_t a, uint8_t, time_t, uint32_t) { punktow++, ost = a; }
  void widok(int n, int, int16_t *a, uint8_t *b) {
    for (int i = 0; i < n; i++) a[i] = ost - (n - 1 - i), b[i] = punktow >= n;
  }
};
static bool hmc = false, qmc = false;
static float obrot = 0;  // stopnie
struct MiekkieI2C {
  int d, c;
  MiekkieI2C(int d_, int c_) : d(d_), c(c_) {}
  bool jest(uint8_t x) { return d == 27 && c == 22 && ((x == 0x1E && hmc) || (x == 0x0D && qmc)); }
  bool czytaj(uint8_t x, uint8_t a, uint16_t &v) {
    const int16_t X = 400 * cosf(obrot / 57.3f), Y = 400 * sinf(obrot / 57.3f);
    v = 0;
    if (x == 0x1E) v = a == 0x0A ? 0x4834 : a == 0x0B ? 0x3433 : a == 3 ? X : a == 5 ? 200 : Y;
    if (x == 0x0D) {
      const uint16_t w = a == 0 ? X + 300 : a == 2 ? Y : 200;  // przesuniety srodek
      v = a == 0x0D ? 0xFF00 : (uint16_t) (w << 8 | w >> 8);
    }
    return jest(x);
  }
  bool pisz(uint8_t x, uint8_t, uint16_t) { return jest(x); }
  bool pisz1(uint8_t x, uint8_t, uint8_t) { return jest(x); }
  static void czekaj(int) {}
};
}
#include "../firmware/moduly/bme280.h"
#include "czujnik_bme_bez.h"
#include "../firmware/moduly/ruch_czip.h"
#include "ruch_bez.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static void czas(Ruch &r, int s) {
  for (int i = 0; i < s * 5; i++) esphome::ms += 200, r.tick(esphome::ms, true);
}
static Ruch *teraz = nullptr;  // w module jest jeden obiekt ruch
static void start(Ruch &r) {
  teraz = &r;
  r.start();
  CzujnikBme::obok = [](int io) { return teraz->na_pinie(io); };
}
static void kalibruj(Ruch &r) {
  r.kalibracja();
  for (int i = 0; i < 200; i++) obrot += 4, esphome::ms += 200, r.tick(esphome::ms, true);
  r.kalibracja_koniec();
}
static bool jest(const char *a, const char *b) { return a && !strcmp(a, b); }
int main() {
  Ruch a;
  start(a);
  qmc = true;
  czas(a, 40);
  sprawdz(a.kompas() && jest(a.uklad(), "QMC5883L") && !a.drugi(), "jeden kompas, bez wyboru");
  kalibruj(a);
  sprawdz(a.skalibrowany(), "skalibrowany");
  hmc = true;
  czas(a, 200);
  sprawdz(jest(a.uklad(), "QMC5883L") && jest(a.drugi(), "HMC5883L") && a.skalibrowany(), "drugi widoczny, pierwszy pracuje dalej z kalibracja");
  a.zmien();
  sprawdz(jest(a.uklad(), "HMC5883L") && !a.skalibrowany(), "po zmianie drugi, jeszcze bez kalibracji");
  kalibruj(a);
  a.zmien();
  sprawdz(jest(a.uklad(), "QMC5883L") && a.skalibrowany(), "powrot: stara kalibracja jest");
  a.zmien();
  czas(a, 100);
  sprawdz(jest(a.uklad(), "HMC5883L") && a.skalibrowany(), "kazdy ma wlasna kalibracje");
  a.zmien();
  Ruch b;
  esphome::ms = 0;
  pogoda::czujniki = {};
  start(b);
  czas(b, 60);
  sprawdz(jest(b.uklad(), "QMC5883L") && b.skalibrowany() && jest(b.drugi(), "HMC5883L"), "wybor przetrwal restart");
  qmc = false;
  czas(b, 100);
  sprawdz(b.kompas() && jest(b.uklad(), "HMC5883L") && b.skalibrowany() && !b.drugi(), "po odlaczeniu wybranego pracuje drugi ze swoja kalibracja");
  puts("Wszystko dobrze");
}
