// Test szukania i odczytu BMP280 / BME280 (firmware/moduly/czujnik_bme.h) na udawanej magistrali, na komputerze:
//   sed '/#include "/d' firmware/moduly/czujnik_bme.h > /tmp/czujnik_bme_bez.h
//   g++ -std=c++20 -Wall -I/tmp -o /tmp/test_czujnik_bme narzedzia/test_czujnik_bme.cpp && /tmp/test_czujnik_bme
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <string>
#define Z_BME
#define TL(x) (x)
typedef int nvs_handle_t;
typedef int esp_err_t;
enum { ESP_OK = 0, NVS_READONLY = 0, NVS_READWRITE = 1 };
static std::string nvs;
static int nvs_get_blob(int, const char *, void *d, size_t *r) {
  if (nvs.empty()) return 1;
  *r = nvs.size();
  memcpy(d, nvs.data(), nvs.size());
  return 0;
}
static int nvs_set_blob(int, const char *, const void *d, size_t r) { return nvs.assign((const char *) d, r), 0; }
static int nvs_commit(int) { return 0; }
static void nvs_close(int) {}
namespace esphome {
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
// układ na pinach SDA, SCL; -1 = odłączony
static int u_sda = -1, u_scl = -1, u_adres = 0x76, zapytan = 0;
static uint8_t rej[256];
static int u_drugi = 0;
struct MiekkieI2C {
  int d, c;
  MiekkieI2C(int d_, int c_) : d(d_), c(c_) { zapytan++; }
  bool jest(uint8_t x) { return d == u_sda && c == u_scl && (x == u_adres || (u_drugi && x == u_drugi)); }
  bool czytaj(uint8_t x, uint8_t a, uint16_t &v) { return v = rej[a] << 8 | rej[(uint8_t) (a + 1)], jest(x); }
  bool pisz(uint8_t x, uint8_t, uint16_t) { return jest(x); }
  bool pisz1(uint8_t x, uint8_t, uint8_t) { return jest(x); }
  static void czekaj(int) {}
};
}
#include "../firmware/moduly/bme280.h"
#include "czujnik_bme_bez.h"
using namespace kolaj;
static int nr = 0, podane = 0, slot = -9;
static float ost_t = NAN, ost_c = NAN;
static uint32_t ms = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static void czas(CzujnikBme &b, int s) {
  while (s--) ms += 1000, b.tick(0, false, ms);
}
static void nowy(CzujnikBme &b) {
  ms = 0, podane = 0, slot = -9, ost_c = NAN;
  pogoda::czujniki = {};
  b.podaj = [](int s, float t, float) { podane++, slot = s, ost_t = t; };
  b.podaj_cis = [](float p) { ost_c = p; };
  b.start();
}
int main() {
  auto &cz = pogoda::czujniki;
  const int kal[12] = {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000};
  for (int i = 0; i < 12; i++) rej[0x88 + 2 * i] = kal[i] & 0xFF, rej[0x89 + 2 * i] = kal[i] >> 8 & 0xFF;
  rej[0xD0] = 0x58;
  const int32_t ap = 415148, at = 519888;
  rej[0xF7] = ap >> 12, rej[0xF8] = ap >> 4 & 0xFF, rej[0xF9] = ap << 4 & 0xFF;
  rej[0xFA] = at >> 12, rej[0xFB] = at >> 4 & 0xFF, rej[0xFC] = at << 4 & 0xFF;
  {
    CzujnikBme b;
    nowy(b);
    czas(b, 100);
    sprawdz(!b.wykryty() && !cz.z[0] && !cz.z[1], "bez czujnika nic nie zajmuje");
    u_sda = 27, u_scl = 22;
    czas(b, 35);
    sprawdz(b.jest() && b.sda() == 27 && b.scl() == 22, "znaleziony na IO27 / IO22");
    sprawdz(cz.z[0] && cz.z[1] && b.na_pinie(22) && b.na_pinie(27), "oba piny zajete");
    sprawdz(slot == 0 && fabsf(ost_t - 25.08f) < 0.02f && fabsf(ost_c - 1006.53f) < 0.05f, "temperatura i cisnienie podane");
    czas(b, 700);
    sprawdz(b.w.punktow >= 1 && b.w.ost == 10065, "punkt wykresu");
    czas(b, 600 * 20);
    sprawdz(fabsf(b.zmiana3h() - 1.8f) < 0.01f, "zmiana z 3 godzin");
    u_sda = -1;
    czas(b, 120);
    sprawdz(b.wykryty() && !b.jest() && cz.z[0], "chwilowy brak: miejsce zostaje, wartosci znikaja");
    u_sda = 27;
    czas(b, 40);
    sprawdz(b.jest(), "wraca sam");
    u_sda = -1;
    czas(b, 340);
    sprawdz(!b.wykryty() && !cz.z[0] && !cz.z[1] && cz.bme == -1 && std::isnan(ost_c), "dlugi brak: piny oddane");
    u_sda = 19, u_scl = 23;
    czas(b, 40);
    sprawdz(b.jest() && b.sda() == 19 && !cz.z[0], "zamienione przewody na linii karty SD");
  }
  {
    CzujnikBme b;
    nowy(b);
    czas(b, 8);
    sprawdz(b.jest() && slot == 0, "po restarcie od razu, na zapamietanym miejscu");
    cz.t[0] = pogoda::PIN_DHT;
    czas(b, 40);
    sprawdz(slot == 1, "DHT22 na pierwszym miejscu: przenosi sie na drugie");
    cz.t[1] = pogoda::PIN_DHT;
    podane = 0;
    czas(b, 40);
    sprawdz(!podane && b.jest() && b.miejsce() == -1, "dwa DHT22: samo cisnienie");
  }
  nvs.clear();
  {
    CzujnikBme b;
    nowy(b);
    czas(b, 25);
    sprawdz(b.jest() && !podane, "pierwszy raz: 30 s czeka, az zglosi sie DHT22");
    czas(b, 40);
    sprawdz(podane && slot == 0, "potem zajmuje wolne miejsce");
    u_drugi = 0x77;
    czas(b, 65);
    sprawdz(b.drugi() && !std::isnan(b.o2.hpa), "drugi na tych samych przewodach");
    u_adres = 0;
    czas(b, 100);
    sprawdz(b.jest() && !std::isnan(b.o.hpa), "glowny zamilkl: zastepuje go drugi");
    czas(b, 400);
    sprawdz(b.jest() && !b.drugi(), "stary glowny zapomniany");
    u_adres = 0x76, u_drugi = 0;
    czas(b, 400);
    sprawdz(b.jest(), "i odwrotnie");
    MiekkieI2C m(27, 22), stary(19, 23);
    sprawdz(b.przyjmij(stary, 19, 23, 0x76) && !b.przyjmij(m, 27, 22, 0x76), "drugi czujnik nie zabiera miejsca pierwszemu");
  }
  nvs.clear();
  {
    u_sda = 27, u_scl = 22;
    CzujnikBme b;
    nowy(b);
    cz.g[1] = cz.z[1] = true;
    czas(b, 100);
    sprawdz(!b.wykryty(), "pin z GPS nietykany");
    cz.g[1] = cz.z[1] = false;
    czas(b, 40);
    sprawdz(b.jest(), "GPS odlaczony: znaleziony");
    cz.g[1] = cz.z[1] = true;
    czas(b, 2);
    sprawdz(!b.wykryty() && cz.z[1] && !cz.z[0], "GPS wlaczony recznie: ustepuje");
  }
  nvs.clear();
  {
    bateria.wl = true, bateria.sda = 23, bateria.scl = 22;
    u_sda = 23, u_scl = 22;
    CzujnikBme b;
    nowy(b);
    cz.zajmij(0);
    czas(b, 40);
    sprawdz(b.jest() && !cz.z[1], "razem z miernikiem baterii na jednej parze");
    u_sda = -1;
    czas(b, 340);
    sprawdz(!b.wykryty() && cz.z[0], "po zgubieniu pin zostaje przy mierniku");
  }
  printf("wszystko dobrze\n");
}
