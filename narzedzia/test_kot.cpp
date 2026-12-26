// g++ -std=c++17 -Wall -I firmware/kot narzedzia/test_kot.cpp -o /tmp/test_kot && /tmp/test_kot
#include <cstdlib>
#include "kot.h"
using namespace kot;
static int nr = 0;
static void ma(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static uint32_t ms = 1000;
static void jedz(Kot &k, int o, float cel) {
  k.rusz(o, 0, ms);
  k.rusz(o, cel - k.poz[o], ms);
}
static void skalibruj(Kot &k) {
  k.ustaw_kalibracje(true, ms);
  for (int o = 0; o < OSI; o++) {
    jedz(k, o, 1000), ma(k.zapisz_granice(o, 0, ms), "min");
    jedz(k, o, 2000), ma(k.zapisz_granice(o, 1, ms), "max");
  }
  k.ustaw_kalibracje(false, ms);
  static const float R[4][3] = {{1100, 1200, 1500}, {1800, 1250, 1550}, {1700, 1700, 1400}, {1200, 1650, 1450}};
  for (int r = 0; r < 4; r++) {
    for (int o = 0; o < 3; o++) jedz(k, o, R[r][o]);
    ma(k.zapisz_rog(r, ms), "rog");
  }
}
int main() {
  Kot k;
  k.los = [] { return (uint32_t) rand(); };
  ma(!k.baw_sie(ms) && k.tryb == STOI && !k.laser, "bez kalibracji nie ma zabawy");
  ma(!k.zapisz_granice(0, 0, ms), "granice tylko w kalibracji");
  k.ustaw_kalibracje(true, ms);
  ma(!k.zapisz_granice(0, 0, ms), "serwo bez sygnalu nie zapisze granicy");
  k.rusz(0, 40, ms);
  ma(k.czynne[0] && !k.czynne[1] && k.poz[0] == 1500, "pierwszy ruch tylko wlacza jedno serwo");
  k.rusz(0, 5000, ms);
  ma(k.poz[0] == US_MAX, "nigdy poza zakres serwa");
  k.zapisz_granice(0, 0, ms);
  ma(!k.zapisz_granice(0, 1, ms), "min = max odrzucone");
  k = Kot{};
  k.los = [] { return (uint32_t) rand(); };
  skalibruj(k);
  ma(k.pole_ok() && k.zapisz, "pole gotowe");
  k.rusz(0, 5000, ms);
  ma(k.poz[0] == 2000, "poza kalibracja granica trzyma");
  k.ustaw_laser(true, ms);
  ma(k.laser, "laser recznie");
  k.krok(ms += 59000, true), ma(k.laser, "59 s: swieci");
  k.krok(ms += 2000, true), ma(!k.laser && k.tryb == STOI, "minuta bez polecen: gasnie");
  // obrys: laser rusza dopiero w pierwszym rogu, objeżdża brzeg i gaśnie
  ma(k.obrysuj(ms) && !k.laser, "obrys: start bez lasera");
  int kroki = 0, rogi = 0;
  while (k.tryb == OBRYS && kroki++ < 5000) {
    k.krok(ms += 20, true);
    for (int r = 0; r < 4; r++)
      if (k.laser && std::fabs(k.poz[0] - k.d.rog[r][0]) < 1 && std::fabs(k.poz[1] - k.d.rog[r][1]) < 1 && std::fabs(k.poz[2] - k.d.rog[r][2]) < 1) rogi |= 1 << r;
  }
  ma(rogi == 15 && k.tryb == STOI && !k.laser, "obrys: wszystkie rogi, potem koniec");
  // zabawa: 30 minut, kropka zawsze w polu; sprawdzenie w płaszczyźnie serw 1 i 2 (pole wypukłe)
  k.minuty = 30;
  for (int s = 1; s <= 10; s += 3) {
    k.szybkosc = s;
    ma(k.baw_sie(ms), "zabawa");
    const uint32_t od = ms;
    float maks = 0, zakres[2] = {9999, 0}, byl[3];
    bool w_polu = true, pierwszy = true;
    while (k.tryb == ZABAWA) {
      k.krok(ms += 20, true);
      for (int r = 0; r < 4; r++) {
        const float *a = k.d.rog[r], *b = k.d.rog[(r + 1) % 4];
        if ((b[0] - a[0]) * (k.poz[1] - a[1]) - (b[1] - a[1]) * (k.poz[0] - a[0]) < -1) w_polu = false;
      }
      if (!pierwszy) for (int o = 0; o < 3; o++) maks = std::max(maks, std::fabs(k.poz[o] - byl[o]));
      pierwszy = false;
      std::copy(k.poz, k.poz + 3, byl);
      zakres[0] = std::min(zakres[0], k.poz[0]), zakres[1] = std::max(zakres[1], k.poz[0]);
    }
    printf("   szybkosc %d: najwiekszy krok %.1f us na 20 ms, serwo 1 od %.0f do %.0f\n", s, maks, zakres[0], zakres[1]);
    ma(w_polu, "nigdy poza polem");
    ma(ms - od >= 1800000 && ms - od < 1800100 && !k.laser, "koniec po 30 min, laser zgaszony");
    ma(zakres[1] - zakres[0] > 450, "korzysta z calego pola");
    ma(maks < 60, "bez skokow");
  }
  k.baw_sie(ms);
  for (int i = 0; i < 200; i++) k.krok(ms += 20, true);
  ma(k.laser, "zabawa trwa");
  for (int i = 0; i < 1600; i++) k.krok(ms += 20, false);
  ma(k.tryb == STOI && !k.laser, "30 s bez Wi-Fi: stop");
  k.baw_sie(ms);
  k.krok(ms += 2000, true), k.krok(ms += 20, true);
  k.ustaw_laser(false, ms), ma(k.tryb == STOI, "wylaczenie lasera konczy zabawe");
  // zapis i odczyt
  Kot n;
  n.wczytaj(k.d), ma(n.pole_ok() && !n.laser && n.tryb == STOI, "po restarcie: kalibracja jest, laser zgaszony");
  Dane zle = k.d;
  zle.rog[2][1] = NAN, n.wczytaj(zle), ma(!n.granice_ok(), "uszkodzone dane odrzucone");
  zle = k.d, zle.gran[0][0] = 100, n.wczytaj(zle), ma(!n.granice_ok(), "granica spoza zakresu odrzucona");
  // ciaśniejsza granica kasuje rogi, które się nie mieszczą
  k.ustaw_kalibracje(true, ms);
  jedz(k, 0, 1750), k.zapisz_granice(0, 1, ms);
  ma(k.d.sa_rogi == (15 & ~2) && !k.pole_ok(), "rog 2 trzeba ustawic od nowa");
  k.skasuj(ms), ma(k.d.sa_gran == 0x3F, "jedno nacisniecie nie kasuje");
  k.skasuj(ms + 6000), ma(k.d.sa_gran == 0x3F, "drugie po 6 s tez nie");
  k.skasuj(ms + 7000), ma(!k.d.sa_gran && !k.d.sa_rogi, "dwa szybkie kasuja");
  // przepełnienie millis()
  Kot p;
  p.los = [] { return (uint32_t) rand(); };
  ms = 0xFFFFFFFF - 20000;
  skalibruj(p), p.minuty = 1, p.baw_sie(ms);
  int c = 0;
  while (p.tryb == ZABAWA && c < 10000) p.krok(ms += 20, true), c++;
  ma(c * 20 >= 60000 && c * 20 < 60100, "czas zabawy przez przepelnienie licznika");
  {  // suwaki (0.2.0)
    Kot k;
    skalibruj(k);
    k.ustaw(0, 1500, ms), ma(k.poz[0] == 1500 && k.tryb == RECZNY, "suwak ustawia serwo");
    k.ustaw(0, 2400, ms), ma(k.poz[0] == 2000, "suwak nie wychodzi poza MAX");
    k.ustaw(0, 600, ms), ma(k.poz[0] == 1000, "ani poza MIN");
    k.ustaw(3, 1500, ms), k.ustaw(-1, 1500, ms), k.ustaw(0, NAN, ms), ma(k.poz[0] == 1000, "zly numer i brak liczby nic nie ruszaja");
  }
  puts("wszystko OK");
}
