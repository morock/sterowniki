// Test strażnika modułów (firmware/moduly/straznik.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_straznik narzedzia/test_straznik.cpp && ./test_straznik
#include <cstdlib>
#include "../firmware/moduly/straznik.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static time_t czas = 1798036200;  // 14:30 UTC
static void s(Obecnosc &o, int n, bool jest, bool siec = true) {
  while (n--) o.tick(jest, siec, ++czas);
}
int main() {
  setenv("TZ", "UTC", 1);
  Obecnosc a;
  s(a, 300, true);
  s(a, 3000, false);
  sprawdz(!a.milczy() && !a.znany(), "gosc na 5 minut nie jest pilnowany");
  Obecnosc b;
  s(b, 600, true);
  s(b, 600, false);
  sprawdz(!b.milczy() && b.znany(), "10 minut ciszy: tylko na liscie");
  const std::string t = b.opis();
  s(b, 600, false);
  sprawdz(b.milczy() && b.opis() == t, "20 minut: ostrzezenie, opis bez zmian");
  sprawdz(t.size() <= 41 && t.find("nie odpowiada od ") == 0, "opis z godzina miesci sie w oknie");
  s(b, 1, true);
  sprawdz(!b.milczy(), "wrocil: koniec");
  s(b, 7200, false, false);
  sprawdz(!b.milczy(), "wlasna siec nie dziala: nikt nie jest winny");
  s(b, 1200, false);
  sprawdz(b.milczy(), "siec wrocila, modul nie");
  s(b, 90000, false);
  sprawdz(!b.milczy() && !b.znany(), "po dobie znika");
  Obecnosc c;
  for (int i = 0; i < 700; i++) c.tick(true, true, 0);
  for (int i = 0; i < 1300; i++) c.tick(false, true, 0);
  sprawdz(c.milczy() && c.opis() == "nie odpowiada", "bez godziny");
  puts("Wszystko OK");
}
