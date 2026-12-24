// Test wspólnych domowników: g++ -std=c++17 -Wall -I firmware/moduly narzedzia/test_osoby.cpp -o /tmp/t && /tmp/t
#include <cassert>
#include <cstdio>
#include <functional>
#include <random>
#include <vector>
#include "osoby.h"
using namespace kolaj;
static std::mt19937 rng(7);
static uint32_t czas = 0;
struct Mod { Osoby o; OsobaDane d[OSOB]{}; bool spi = false; int zapisow = 0; };
static Mod *M;
static void uzyj(Mod &m) {
  M = &m;
  m.o.wspolne = true;
  m.o.czytaj = [](int i, OsobaDane &x) { x = M->d[i]; return x.o.imie[0] != 0; };
  m.o.wstaw = [](int i, const OsobaDane *x) { M->zapisow++; if (x) M->d[i] = *x; else M->d[i] = {}; return true; };
  m.o.zegar = [] { return czas; };
  m.o.los = [] { return (uint32_t) rng(); };
}
static int znajdz(Mod &m, const char *n) { for (int i = 0; i < OSOB; i++) if (!strcmp(m.d[i].o.imie, n)) return i; return -1; }
static void ustaw(Mod &m, int i, const char *n, int pin = 0) {
  uzyj(m);
  char x[16] = {};  // n moze wskazywac na to samo miejsce
  snprintf(x, sizeof(x), "%s", n);
  memcpy(m.d[i].o.imie, x, sizeof(x));
  if (pin) m.d[i].o.ma_pin = 1, m.d[i].o.skrot[0] = pin;
  if (!x[0]) m.d[i] = {};
  m.o.zmiana(i);
}
static int dodaj(Mod &m, const char *n, int pin = 0) { for (int i = 0; i < OSOB; i++) if (!m.d[i].o.imie[0]) { ustaw(m, i, n, pin); return i; } assert(0); return -1; }
static int pakietow;
static uint32_t ms = 20000;
// jedna runda = skróty wszystkich, potem wysyłanie po jednym pakiecie co 200 ms; straty = ile % pakietów ginie
static void runda(std::vector<Mod> &v, int straty = 0) {
  for (auto &a : v) if (!a.spi) for (auto &b : v) if (&a != &b && !b.spi && (int) (rng() % 100) >= straty) { uzyj(b); b.o.slysze(a.o.skrot(), ms); }
  for (int t = 0; t < 40; t++, ms += 200)
    for (auto &a : v) {
      if (a.spi || !a.o.pora(ms)) continue;
      const int k = __builtin_ctz(a.o.do_wyslania);
      a.o.do_wyslania &= ~(1 << k);
      OsobaPaczka x;
      uzyj(a);
      if (!a.o.paczka(k, x)) continue;
      pakietow++;
      for (auto &b : v) if (&a != &b && !b.spi && (int) (rng() % 100) >= straty) { OsobaPaczka y = x; uzyj(b); b.o.przyjmij(y); }
    }
  ms += 52000;
}
static bool zgodne(std::vector<Mod> &v) { for (auto &m : v) if (!m.spi && m.o.skrot() != v[0].o.skrot()) return false; return true; }
static void start(std::vector<Mod> &v) { for (auto &m : v) { uzyj(m); m.o.start(); } }
int main() {
  int nr = 0;
  auto ok = [&](bool x, const char *co) { printf("%s %d %s\n", x ? "ok " : "ZLE", ++nr, co); if (!x) exit(1); };
  {
    std::vector<Mod> v(10); start(v); czas = 1800000000;
    dodaj(v[0], "Ala", 5); runda(v);
    bool w = true; for (auto &m : v) w &= znajdz(m, "Ala") >= 0 && m.d[znajdz(m, "Ala")].o.skrot[0] == 5;
    ok(w && zgodne(v), "nowa osoba z PIN-em na wszystkich modulach");
    pakietow = 0; for (int i = 0; i < 20; i++) runda(v);
    ok(pakietow == 0, "bez zmian jest cisza");
    int z = 0; for (auto &m : v) z += m.zapisow; ok(z == 9, "jeden zapis w pamieci na modul");
    czas += 10; ustaw(v[3], znajdz(v[3], "Ala"), "Alicja"); runda(v);
    w = true; for (auto &m : v) w &= znajdz(m, "Alicja") >= 0 && znajdz(m, "Ala") < 0; ok(w && zgodne(v), "zmiana imienia z innego modulu");
    v[5].spi = true; czas += 10; ustaw(v[2], znajdz(v[2], "Alicja"), ""); runda(v); v[5].spi = false; runda(v); runda(v);
    w = true; for (auto &m : v) w &= znajdz(m, "Alicja") < 0; ok(w && zgodne(v), "spiacy modul nie przywraca usunietej osoby");
    czas += 10; dodaj(v[5], "Alicja", 9); runda(v); runda(v);
    w = true; for (auto &m : v) w &= znajdz(m, "Alicja") >= 0; ok(w && zgodne(v), "usunieta osoba dodana ponownie");
  }
  {
    std::vector<Mod> v(3); czas = 0;
    for (int k = 0; k < 2; k++) { strcpy(v[k].d[k].o.imie, k ? "olek" : "Olek"); v[k].d[k].o.ma_pin = 1; v[k].d[k].o.skrot[0] = k + 1; }
    strcpy(v[1].d[1].p[0].napis, "Lampa"); strcpy(v[0].d[1].o.imie, "Ewa");
    start(v); runda(v); runda(v);
    bool w = zgodne(v); for (auto &m : v) { const int i = znajdz(m, "olek"); w &= i >= 0 && m.d[i].o.skrot[0] == 2 && znajdz(m, "Olek") < 0 && znajdz(m, "Ewa") >= 0; }
    ok(w, "osoby sprzed 0.41 lacza sie po imieniu, wygrywa pelniejszy panel");
    czas = 1800000000; v[0].spi = true; dodaj(v[1], "Iga", 3); runda(v); v[0].spi = false; v[1].spi = v[2].spi = true;
    czas += 100; ustaw(v[0], znajdz(v[0], "Ewa"), "Iga", 4); v[1].spi = v[2].spi = false;
    for (int i = 0; i < 4; i++) runda(v);
    w = zgodne(v); for (auto &m : v) { int n = 0; for (auto &d : m.d) n += !strcmp(d.o.imie, "Iga"); w &= n == 1 && m.d[znajdz(m, "Iga")].o.skrot[0] == 4; }
    ok(w, "to samo imie pod dwoma numerami: zostaje nowsze, jedno");
  }
  {
    std::vector<Mod> v(4); czas = 1800000000; start(v);
    for (int k = 0; k < 4; k++) { uzyj(v[k]); v[k].spi = true; }
    for (int k = 0; k < 8; k++) dodaj(v[k % 2], ("O" + std::to_string(k)).c_str());
    for (auto &m : v) m.spi = false;
    pakietow = 0; for (int i = 0; i < 30; i++) runda(v);
    ok(v[0].o.pelno, "siodma osoba: modul zglasza brak miejsca"); ok(pakietow < 400, "pelna lista nie zalewa sieci");
  }
  {
    OsobaPaczka x{}; x.id = 5; x.nr = 3; memset(x.d.o.imie, 'A', 16); memset(x.d.p, 'B', sizeof(x.d.p));
    Mod m; uzyj(m); m.o.start(); m.o.przyjmij(x); ok(strlen(m.d[5].o.imie) + strlen(m.d[0].o.imie) == 15, "za dlugie napisy obciete");
    m.o.wspolne = false; x.id = 9; x.nr = 9; ok(!m.o.przyjmij(x), "wylaczone wspolne listy: nic nie przychodzi");
  }
  int zbiezne = 0;
  for (int proba = 0; proba < 300; proba++) {  // losowe zmiany, uspienia i 30% zgubionych pakietow
    std::vector<Mod> v(5); czas = proba % 3 ? 1800000000 : 0; start(v);
    for (int k = 0; k < 40; k++) {
      Mod &m = v[rng() % 5]; czas += czas ? rng() % 3 : 0;
      const int i = rng() % OSOB; char n[8]; snprintf(n, 8, "P%u", (unsigned) (rng() % 5));
      if (!m.d[i].o.imie[0]) { if (znajdz(m, n) < 0) ustaw(m, i, n, rng() % 200 + 1); }
      else if (rng() % 3 == 0) ustaw(m, i, "");
      else ustaw(m, i, m.d[i].o.imie, rng() % 200 + 1);
      v[rng() % 5].spi = rng() % 2;
      if (rng() % 2) runda(v, 30);
    }
    for (auto &m : v) m.spi = false;
    ms += 700000;
    for (int i = 0; i < 25; i++) runda(v, 10);
    bool w = zgodne(v);
    for (auto &m : v) for (int i = 0; i < OSOB; i++) for (int j = i + 1; j < OSOB; j++) if (m.d[i].o.imie[0]) w &= strcmp(m.d[i].o.imie, m.d[j].o.imie) != 0;
    zbiezne += w;
  }
  printf("zbiezne %d / 300\n", zbiezne);
  ok(zbiezne == 300, "300 losowych przebiegow z gubieniem pakietow: wszedzie ta sama lista");
}
