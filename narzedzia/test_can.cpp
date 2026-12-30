// Test nasłuchu CAN (firmware/moduly/can_dane.h), na komputerze:
//   g++ -std=c++17 -Wall -pthread -o test_can narzedzia/test_can.cpp && ./test_can
#include <cstdlib>
#include <memory>
#include <thread>
#include "../firmware/moduly/can_dane.h"
using namespace kolaj;
static int nr = 0;
static void spr(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  char b[80];
  CanRamka r{1500000, 0x320, 3, {1, 0xAB, 0xFF}};
  can_wiersz(b, sizeof(b), 1798600000123456ull, r);
  spr(!strcmp(b, "(1798600000.123456) can0 320#01ABFF\n"), "wiersz candump");
  CanRamka e{0, 0x18DAF110 | CAN_EXT, 8, {1, 2, 3, 4, 5, 6, 7, 8}};
  spr(can_wiersz(b, sizeof(b), 5, e) < 60 && !strcmp(b, "(0000000000.000005) can0 18DAF110#0102030405060708\n"), "dlugi numer, miesci sie w 60 znakach");
  e.id |= CAN_RTR, can_wiersz(b, sizeof(b), 5, e);
  spr(strstr(b, "#R\n"), "ramka RTR");
  CanTabela t;
  spr(t.dodaj(r) && !t.dodaj(r), "nowy numer to zmiana, powtorka nie");
  r.d[1] = 5;
  spr(t.dodaj(r) && t.w[0].zm[1] == 0 && t.w[0].zm[0] == 255 && t.w[0].d[1] == 5, "zmieniony bajt zaznaczony");
  t.sekunda();
  spr(t.w[0].hz == 3 && t.w[0].zm[1] == 1 && t.w[0].zm[0] == 255, "czestosc i wiek zmiany");
  for (int i = 100; i > 0; i--) t.dodaj({0, (uint32_t) i, 8, {}});
  bool ok = t.n == CanTabela::ILE && t.pelna;
  for (int i = 1; i < t.n; i++) ok &= t.w[i - 1].id < t.w[i].id;
  spr(ok, "tabela po kolei i nie wychodzi poza koniec");
  // kolejka: jeden watek pisze, drugi czyta
  CanKolejka k;
  std::unique_ptr<CanRamka[]> w(new CanRamka[256]);
  k.w = w.get(), k.ile = 256;
  const uint32_t N = 2000000;
  std::thread p([&] { for (uint32_t i = 1; i <= N; i++) k.wloz({i, i * 7, 8, {}}); });
  uint32_t ile = 0, ost = 0;
  bool dobrze = true;
  CanRamka x;
  while (ost < N && ile + k.zgubione < N) {
    if (!k.wez(x)) continue;
    dobrze &= x.us > ost && x.id == x.us * 7, ost = x.us, ile++;
  }
  p.join();
  while (k.wez(x)) dobrze &= x.us > ost && x.id == x.us * 7, ost = x.us, ile++;
  spr(dobrze && ile + k.zgubione == N, "kolejka: po kolei, w calosci, zgubione policzone");
  puts("Wszystko dobrze");
}
