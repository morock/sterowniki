// Termopara MAX6675 na ekspanderze PCF8575 (wejscia.h): odczyt, awarie i licznik podajnika w trakcie.
// g++ -std=c++17 -Wall -I narzedzia/zaslepki_wejscia narzedzia/test_max6675.cpp -o /tmp/t && /tmp/t
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#define private public
#include "../firmware/moduly/wejscia.h"
#undef private
using namespace kolaj;
using namespace esphome::i2c;

struct Uklad : I2CBus {
  bool jest = true, modul = true, ekspander = true;
  uint16_t wy = 0xFFFF, ramka = 0;
  int nr = 0, transakcje = 0, odczyty = 0;
  bool podajnik = false;
  uint32_t t = 0, cs_od = 0;
  int za_szybko = 0;
  ErrorCode write(uint8_t a, const uint8_t *d, size_t) override {
    transakcje++;
    if (a != 0x21 || !ekspander) return ERROR_NOT_ACKNOWLEDGED;
    const uint16_t n = d[0] | d[1] << 8;
    const bool cs0 = !(wy & Wejscia::MAX_CS), cs = !(n & Wejscia::MAX_CS), s0 = wy & Wejscia::MAX_SCK, s = n & Wejscia::MAX_SCK;
    if (cs && !cs0) nr = 0, odczyty++, za_szybko += t - cs_od < 220;
    if (!cs && cs0) cs_od = t;
    if (cs && cs0 && s0 && !s) nr++;
    wy = n;
    return ERROR_OK;
  }
  ErrorCode read(uint8_t a, uint8_t *d, size_t) override {
    transakcje++;
    if (a != 0x21 || !ekspander) return ERROR_NOT_ACKNOWLEDGED;
    uint16_t v = wy;
    if (modul && !(wy & Wejscia::MAX_CS) && !(ramka >> (15 - std::min(nr, 15)) & 1)) v &= ~Wejscia::MAX_SO;
    if (podajnik) v &= ~2;
    d[0] = v, d[1] = v >> 8;
    return ERROR_OK;
  }
};
static int zle = 0, ile = 0;
static void ok(bool w, const char *n) { ile++; if (!w) zle++, printf("ZLE: %s\n", n); }
static uint16_t ramka(float t, bool przerwa = false) { return (uint16_t) (t * 4) << 3 | (przerwa ? 4 : 0); }

int main() {
  float t;
  ok(max6675_dekoduj(ramka(182.25f), t) == MAX_OK && t == 182.25f, "dekodowanie");
  ok(max6675_dekoduj(ramka(1023.75f), t) == MAX_OK && t == 1023.75f, "najwieksza");
  ok(max6675_dekoduj(0xFFFF, t) == MAX_BRAK && std::isnan(t), "linia wysoka");
  ok(max6675_dekoduj(0, t) == MAX_BRAK, "linia niska");
  ok(max6675_dekoduj(ramka(20, true), t) == MAX_PRZERWA, "przerwa");

  Uklad u;
  Wejscia w;
  w.start(&u);
  w.wejscie[R_PODAJNIK] = 1;
  uint32_t ms = 1000;
  int maxtr = 0;
  auto bieg = [&](int sek) {
    for (const uint32_t k = ms + sek * 1000; ms < k; ms += 13) {
      u.t = ms;
      const int p = u.transakcje;
      w.ekspander_(ms);
      if (w.adres) maxtr = std::max(maxtr, u.transakcje - p);
      for (int r = 0; r < ROL; r++) w.rola_(r, ms);
    }
  };
  bieg(5);
  ok(w.adres == 0x21 && u.wy == 0xFFFF && u.odczyty == 0 && std::isnan(w.max_temp), "wylaczone: linie zostaja wejsciami");
  u.ramka = ramka(182.25f);
  w.max_wl = true;
  bieg(10);
  ok(w.max_stan == MAX_OK && w.max_temp == 182.25f, "temperatura");
  ok(w.maska == 0xFFFF, "maska bez linii termopary (dziennik)");
  ok(u.za_szybko == 0, "co najmniej 220 ms na pomiar");
  ok(maxtr <= 16, "najwyzej 4 bity na obieg");
  u.ramka = ramka(900);
  const int o = u.odczyty;
  while (u.odczyty == o) bieg(1);
  u.ramka = ramka(183);
  bieg(1);
  ok(w.max_temp < 200, "pojedynczy zly odczyt odrzucony");
  bieg(10);
  ok(w.max_temp == 183, "nowa temperatura");
  for (int i = 0; i < 20; i++) {  // podajnik w trakcie pomiarow
    u.podajnik = true, bieg(1), u.podajnik = false, bieg(1);
  }
  int zal = 0;
  Zdarzenie z;
  while (w.odbierz(z)) zal += z.rola == R_PODAJNIK && z.praca && z.licz;
  ok(zal == 20, "licznik podajnika");
  u.ramka = ramka(0, true);
  bieg(10);
  ok(w.max_stan == MAX_PRZERWA && std::isnan(w.max_temp), "przerwa w przewodzie");
  u.modul = false;
  bieg(10);
  ok(w.max_stan == MAX_BRAK, "modul odlaczony");
  u.modul = true, u.ramka = ramka(60);
  bieg(10);
  ok(w.max_stan == MAX_OK && w.max_temp == 60, "modul wrocil");
  u.ekspander = false;
  bieg(5);
  ok(!w.adres && std::isnan(w.max_temp), "ekspander zniknal");
  u.ekspander = true, u.wy = 0xFFFF;
  bieg(12);
  ok(w.max_temp == 60, "ekspander wrocil");
  w.wejscie[R_POMPA] = 14;
  bieg(3);
  ok(u.wy == 0xFFFF && std::isnan(w.max_temp), "P16 zajete przez pompe: nie ruszamy linii");
  w.wejscie[R_POMPA] = WEJ_BRAK;
  bieg(10);
  w.max_wl = false;
  bieg(1);
  ok(u.wy == 0xFFFF, "po wylaczeniu linie sa znow wejsciami");
  printf("%d/%d\n", ile - zle, ile);
  return zle != 0;
}
