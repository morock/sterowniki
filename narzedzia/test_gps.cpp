// g++ -std=c++20 -Wall -I firmware/gps -I firmware/awaryjny narzedzia/test_gps.cpp -o /tmp/tg && /tmp/tg [katalog na podgląd .ppm]
#include <cassert>
#include "gps_proba.h"
#include "plotno.h"
using namespace gps;
static int ile = 0, zle = 0;
#define SPR(w) do { ile++; if (!(w)) zle++, printf("ZLE %d: %s\n", __LINE__, #w); } while (0)
static std::string z(const std::string &t) { uint8_t s = 0; for (char c : t) s ^= (uint8_t) c; char b[8]; snprintf(b, 8, "*%02X\r\n", s); return "$" + t + b; }
static void daj(Ekran &e, Skladacz &s, const std::string &t, uint32_t ms) { for (char c : t) s.bajt(e.d, (uint8_t) c, ms); }
static void obraz(Ekran &e, const std::string &plik) {
  std::vector<uint16_t> b(320 * 24);
  kolaj::Plotno p; p.p = b.data();
  FILE *f = fopen(plik.c_str(), "wb"); fprintf(f, "P6 320 240 255\n");
  for (p.y0 = 0; p.y0 < 240; p.y0 += 24) {
    e.rysuj(p);
    for (uint16_t q : b) { const uint16_t k = q << 8 | q >> 8; fputc(k >> 8 & 0xF8, f), fputc(k >> 3 & 0xFC, f), fputc(k << 3 & 0xF8, f); }
  }
  fclose(f);
}
int main(int n, char **a) {
  // znane zdanie z sumą spoza tego programu
  { Dane d; SPR(zdanie(d, "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*47", 1000)); SPR(std::abs(d.szer - 48.1173) < 1e-6 && std::abs(d.dlug - 11.516667) < 1e-5 && d.uzyte == 8 && d.wys > 545.3f);
    SPR(!zdanie(d, "$GPGGA,123519,4807.038,N,01131.000,E,1,08,0.9,545.4,M,46.9,M,,*48", 1000) && d.zlych == 1);
    SPR(stopnie("4807.038", "S") < 0 && std::isnan(stopnie("", "N"))); }
  Ekran e; Skladacz s; e.wersja = "0.1.0";
  // szukanie: 9600 na IO27, IO22, 38400 na IO27...
  uint32_t ms = 0; int zmian = 0;
  for (; ms < 13100; ms += 40) zmian += e.sz.tick(e.d, ms, 0);
  SPR(zmian == 9 || zmian == 10); SPR(!e.sz.jest);
  auto r = [&](const char *w) { if (n > 1) obraz(e, std::string(a[1]) + "/" + w + ".ppm"); };
  e.sz = {}; e.ms = 5000; r("1-szuka");
  daj(e, s, z("GPGGA,214101.00,,,,,0,00,99.99,,,,,,") + z("GPRMC,214101.00,V,,,,,,,271226,,,N") + z("GPGSV,1,1,02,05,,,18,12,,,"), 6000);
  e.sz.tick(e.d, 6010, 0); SPR(e.sz.jest && !e.d.pozycja && e.d.sat.size() == 2 && e.slychac() == 1 && std::isnan(e.d.szer));
  e.ms = 95000; r("2-czeka");
  daj(e, s, z("GPGGA,214235.00,5213.78900,N,02100.73450,E,1,07,1.21,112.4,M,38.2,M,,") + z("GPGSA,A,3,05,12,15,20,24,25,29,,,,,,2.10,1.21,1.72") +
      z("GPRMC,214235.00,A,5213.78900,N,02100.73450,E,26.350,077.52,271226,,,A") +
      z("GPGSV,3,1,11,05,60,120,42,12,45,200,38,15,30,080,33,20,22,310,29") + z("GPGSV,3,2,11,24,70,040,45,25,15,150,24,29,50,270,36,02,08,010,12") + z("GPGSV,3,3,11,06,05,300,,19,11,220,17,31,02,090,"), 100000);
  e.ms = 100000;
  SPR(e.d.pozycja && e.d.tryb == 3 && e.d.fix_po == 94 && e.d.sat.size() == 11 && e.slychac() == 9 && e.d.sat[0].sila == 45);
  SPR(std::abs(e.d.predk - 48.8f) < 0.01f && std::abs(e.d.szer - 52.229817) < 1e-5);
  r("3-dane"); e.dotyk(100, 215); SPR(e.s == S_SAT); r("4-satelity"); e.dotyk(170, 215); r("5-surowe"); e.dotyk(319, 220); SPR(e.s == S_WYJDZ); r("6-wyjdz");
  SPR(e.dotyk(60, 170) == K_WYJDZ && e.dotyk(250, 170) == K_STRONA && e.s == S_DANE && e.dotyk(60, 170) == K_NIC);
  // utrata sygnału: nie pokazujemy starej pozycji
  daj(e, s, z("GPGGA,214240.00,,,,,0,00,99.99,,,,,,") + z("GPRMC,214240.00,V,,,,,,,271226,,,N"), 105000); SPR(!e.d.pozycja && std::isnan(e.d.predk) && std::isnan(e.d.hdop));
  SPR(!e.sz.tick(e.d, 110000, 0)); SPR(e.sz.tick(e.d, 111100, 0) && !e.sz.jest && e.sz.nr == 0);
  // czas: znane chwile i zmiany czasu
  Dane d; auto t = [&](int r, int m, int dz, int g) { d.rok = r, d.mies = m, d.dzien = dz, d.sek_dnia = g * 3600; return utc(d); };
  SPR(t(2026, 12, 27, 0) == 1798329600); SPR(t(2024, 2, 29, 12) == 1709208000);
  auto prz = [&](int r, int m, int dz, int g) { const time_t x = t(r, m, dz, g); return w_polsce(x) - x; };
  SPR(prz(2026, 3, 29, 0) == 3600 && prz(2026, 3, 29, 1) == 7200 && prz(2026, 3, 28, 12) == 3600 && prz(2026, 3, 31, 0) == 7200);
  SPR(prz(2026, 10, 25, 0) == 7200 && prz(2026, 10, 25, 1) == 3600 && prz(2026, 10, 24, 12) == 7200 && prz(2026, 10, 31, 0) == 3600 && prz(2026, 7, 1, 0) == 7200 && prz(2026, 12, 27, 0) == 3600);
  // UBX: NAV-SOL z dobrą i złą sumą, potem śmieci losowe
  { Dane u; Skladacz k; std::vector<uint8_t> b = {0x01, 0x06, 4, 0, 1, 2, 3, 0xB5}; uint8_t x = 0, y = 0; for (uint8_t c : b) x += c, y += x;
    auto wyslij = [&](uint8_t psuj) { k.bajt(u, 0xB5, 1), k.bajt(u, 0x62, 1); for (uint8_t c : b) k.bajt(u, c, 1); k.bajt(u, x, 1), k.bajt(u, y ^ psuj, 1); };
    wyslij(0); SPR(u.ubx == 1); wyslij(1); SPR(u.ubx == 1); wyslij(0); SPR(u.ubx == 2);
    srand(7); for (int i = 0; i < 3000000; i++) k.bajt(u, i % 7 ? rand() : "$,*GPGSV\r\n"[rand() % 10], 1); k.od_nowa();
    const uint32_t p = u.zdan; for (char c : z("GPGGA,,,,,,0,00,,,,,,,")) k.bajt(u, c, 1); SPR(u.zdan == p + 1); SPR(u.sat.size() < 200); }
  printf("%d/%d\n", ile - zle, ile); return zle;
}
