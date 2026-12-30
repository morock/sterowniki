// Lista modułów, która rośnie (firmware/moduly/lista_miejsc.h).
//   g++ -std=c++17 -Wall -fsanitize=address -o test_lm narzedzia/test_lista_miejsc.cpp && ./test_lm
#include <cstdio>
#include <cstdlib>
#include "../firmware/moduly/lista_miejsc.h"
struct Czas { unsigned s = 0, c = 0; };
struct M { unsigned ost; char nazwa[24]; Czas straz; };
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  static kolaj::ListaMiejsc<M, 20> l;
  int n = 0;
  for (auto &x : l) n += 1 + x.ost;
  sprawdz(!n && !l.ile() && !l[0].ost && !l[19].nazwa[0] && !l[-1].ost && !l[25].ost, "pusta: petla nic nie robi, kazdy numer jest pusty");
  M *a = l.dodaj();
  a->ost = 5;
  for (int i = 1; i < 20; i++) l.dodaj()->ost = i;
  sprawdz(!l.dodaj() && l.ile() == 20, "wiecej niz 20 sie nie da");
  sprawdz(&l[0] == a && l[0].ost == 5 && l[19].ost == 19, "adres i numer sie nie zmieniaja");
  const auto &c = l;
  for (const auto &x : c) n += x.ost;
  sprawdz(n == 195, "petla przechodzi wszystkie");
  for (auto &x : l) x = {};
  sprawdz(l.ile() == 20 && !l[0].ost, "szukanie od nowa czysci, miejsca zostaja");
  for (auto &x : l) delete &x;
  puts("wszystko dobrze");
}
