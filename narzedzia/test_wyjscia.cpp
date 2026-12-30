// Test wyjść na ekspanderze (firmware/moduly/wy_lista.h) na udawanych układach:
//   g++ -std=c++17 -Wall -o test_wy narzedzia/test_wyjscia.cpp && ./test_wy
#include <cstdio>
#include <cstdlib>
#include "../firmware/moduly/wy_lista.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
struct Uk {
  bool jest = true;
  uint16_t pcf = 0xFFFF;
  uint8_t r[22] = {0xFF, 0xFF};
  uint16_t migniecia = 0;  // MCP: nogi, które choć raz były wyjściem ze stanem 0
  void slad() { migniecia |= (uint16_t) ~(r[0] | r[1] << 8) & (uint16_t) ~(r[0x14] | r[0x15] << 8); }
  void reset() { *this = Uk(); }
  bool ciag(uint8_t, const uint8_t *b, int n) { if (jest) pcf = n == 2 ? b[0] | b[1] << 8 : 0xFF00 | b[0]; return jest; }
  bool odbierz(uint8_t, uint8_t *b, int n) { for (int i = 0; i < n; i++) b[i] = pcf >> (8 * i); return jest; }
  bool czytaj(uint8_t, uint8_t x, uint16_t &v) { v = r[x] << 8 | r[x + 1]; return jest; }
  bool pisz(uint8_t, uint8_t x, uint16_t v) { if (jest) r[x] = v >> 8, slad(), r[x + 1] = v, slad(); return jest; }
};
int main() {
  const WejLista::Uklad P{UW_PCF8574, 27, 22, 0x20}, Q{UW_PCF8575, 27, 22, 0x21}, M{UW_MCP, 27, 22, 0x22}, X{UW_PCF8574, 27, 22, 0x23};
  Uk u;
  WyjLista l;
  const int a = l.dodaj(P, 2);
  sprawdz(a == 0 && !l.maska(0) && !l.gotowe(a) && !strcmp(l.z.w[a].nazwa, "Wyjscie 1"), "nowe wyjscie nie rusza nogi, dopoki nie wybrano stanu");
  l.stan_wl(a, false);
  sprawdz(l.maska(0) == 4 && l.wart(0) == 4 && wy_pisz(u, P, l.maska(0), l.wart(0)) && (u.pcf & 0xFF) == 0xFF, "PCF8574 wylaczone: wszystkie nogi 1, jak po wlaczeniu zasilania");
  l.wl[a] = true;
  sprawdz(wy_pisz(u, P, l.maska(0), l.wart(0)) && (u.pcf & 0xFF) == 0xFB && wy_sprawdz(u, P, l.maska(0), l.wart(0)) == 1, "wlaczone: tylko P2 = 0");
  u.reset();
  sprawdz(wy_sprawdz(u, P, l.maska(0), l.wart(0)) == 0, "zanik zasilania ekspandera zauwazony");
  u.jest = false;
  sprawdz(wy_sprawdz(u, P, l.maska(0), l.wart(0)) == -1 && !wy_pisz(u, P, l.maska(0), l.wart(0)), "brak odpowiedzi zauwazony");
  u.reset();
  u.pcf &= ~1;  // czujnik zwiera P0
  sprawdz(wy_sprawdz(u, P, 4, 4) == 1, "wejscie zwarte do masy na innej nodze nie przeszkadza");

  u.reset();
  const int b = l.dodaj(Q, 9);
  l.stan_wl(b, false), l.wl[b] = true;
  sprawdz(b == 1 && wy_pisz(u, Q, l.maska(1), l.wart(1)) && u.pcf == 0xFDFF, "PCF8575, noga P11");

  u.reset();
  const int c = l.dodaj(M, 7), d = l.dodaj(M, 8);
  l.stan_wl(c, false), l.stan_wl(d, true);
  u.r[0x0C] = 0x55;
  sprawdz(wy_pisz(u, M, l.maska(2), l.wart(2)) && u.r[0] == 0x7F && u.r[1] == 0xFE && u.r[0x14] == 0x80 && u.r[0x15] == 0 && u.r[0x0C] == 0x55, "MCP23017 wylaczone: A7 = 1, B0 = 0, reszta nietknieta");
  sprawdz(!(u.migniecia & 0x80), "MCP23017: przekaznik nie mignal przy ustawianiu");
  l.wl[c] = l.wl[d] = true;
  sprawdz(wy_pisz(u, M, l.maska(2), l.wart(2)) && u.r[0x14] == 0 && u.r[0x15] == 1 && wy_sprawdz(u, M, l.maska(2), l.wart(2)) == 1, "MCP23017 wlaczone: A7 = 0, B0 = 1");
  u.reset();
  sprawdz(wy_sprawdz(u, M, l.maska(2), l.wart(2)) == 0, "MCP23017 po zaniku zasilania zauwazony");

  sprawdz(l.dodaj(P, 2) < 0 && l.dodaj(P, 8) < 0 && l.dodaj(X, 0) < 0 && l.dodaj({UW_PIN, 35, 0, 0}, 0) < 0, "zajeta noga, zla noga, czwarty uklad i IO35 odrzucone");
  l.z.w[a].czas = 2, l.od[a] = 1000, l.wl[b] = true, l.od[b] = 0;
  sprawdz(l.po_czasie(10999) < 0 && l.po_czasie(11000) == a, "samo gasnie po 10 s; bez czasu nie gasnie");
  l.od[a] = 0xFFFFFF00u;
  sprawdz(l.po_czasie(100) < 0 && l.po_czasie(10000) == a, "samo gasnie takze po przewinieciu zegara");
  l.stan_wl(a, true);
  sprawdz(!l.wl[a] && !(l.wart(0) & 4), "zmiana stanu wlaczajacego zostawia wyjscie wylaczone");
  sprawdz(l.wszystkie_wyl(-1) && !l.wl[b] && !l.wl[c] && !l.wszystkie_wyl(-1), "wszystkie wylaczone");
  sprawdz(l.poprawny(), "zapis poprawny");
  l.usun(b);
  sprawdz(l.uklad(27, 22, 0x21) < 0 && l.dodaj(X, 0) == b, "usuniecie zwalnia uklad i miejsce");
  l.z.w[a].czas = 9;
  sprawdz(!l.poprawny(), "uszkodzony zapis odrzucony");

  ZgodyEks z;
  sprawdz(z.znajdz(27, 22, 0x20) < 0, "ekspander jest na poczatku zablokowany");
  z.zmien(27, 22, 0x20, true), z.zmien(27, 22, 0x20, true);
  sprawdz(z.znajdz(27, 22, 0x20) == 0 && z.znajdz(27, 22, 0x21) < 0 && !z.w[1][2], "zgoda tylko dla tego jednego");
  z.zmien(27, 22, 0x20, false);
  sprawdz(z.znajdz(27, 22, 0x20) < 0, "zgode mozna cofnac");
  printf("wszystko dobrze\n");
}
