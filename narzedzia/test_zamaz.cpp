// Test zamazywania nazw w pakiecie diagnostycznym (firmware/moduly/zamaz.h):
//   g++ -std=c++17 -Wall -I firmware/moduly narzedzia/test_zamaz.cpp -o test_zamaz && ./test_zamaz
#include <cstdio>
#include <cstdlib>
#include "zamaz.h"
static int nr = 0;
static void ma(const kolaj::Zamaz &z, const char *t, const char *w) {
  const std::string x = z.zrob(t);
  printf("%2d %s %s\n", ++nr, x == w ? "OK  " : "BLAD", x.c_str());
  if (x != w) exit(1);
}
int main() {
  kolaj::Zamaz z;
  for (const char *s : {"Ania", "Dom Ani", "Dom", "Siec-5G", "Łódź", "x"}) z.dodaj(s);
  ma(z, "Ania: pin", "***: pin");
  ma(z, "ANIA i ania", "*** i ***");
  ma(z, "Aniar zostaje", "Aniar zostaje");
  ma(z, "siec Siec-5G!", "siec ***!");
  ma(z, "Dom Ani w sieci", "*** w sieci");
  ma(z, "Domownicy", "Domownicy");
  ma(z, "miasto Łódź, x", "miasto ***, x");
  ma(z, "HA 192.168.1.20 polaczony", "HA *** polaczony");
  ma(z, "mac AA:BB:CC:DD:EE:FF.", "mac ***");
  ma(z, "godz 12:30:05, wersja 0.51", "godz 12:30:05, wersja 0.51");
  ma(z, "adres https://abc.pl/api/webhook/tajne koniec", "adres *** koniec");
  ma(z, "Kopia \"kuchnia\": 23", "Kopia \"***\": 23");
  ma(z, "uciety \"kuch", "uciety \"***");
  ma(z, "", "");
  printf("Wszystko dobrze\n");
}
