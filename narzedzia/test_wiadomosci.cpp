// Test logiki wiadomości na ekranach (firmware/moduly/wiadomosci.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_wiadomosci narzedzia/test_wiadomosci.cpp && ./test_wiadomosci
#include <cstdio>
#include <cstdlib>
#include "../firmware/moduly/wiadomosci.h"
using namespace kolaj;

static int nr = 0;
static uint32_t ms = 1000;
static bool gluchy[3];  // moduł nie odbiera
static Wiadomosci m[3];
static std::string odp;
static int odpowiedzi = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static void sekundy(int ile) {
  while (ile--) {
    ms += 1000;
    for (auto &x : m) x.tick(ms);
  }
}
static size_t widac() { return m[0].widoczne.size() + m[1].widoczne.size() + m[2].widoczne.size(); }

int main() {
  for (int i = 0; i < 3; i++) {
    m[i].wyslij = [i](const SyncWiadomosc &p) {
      for (int j = 0; j < 3; j++)
        if (j != i && !gluchy[i] && !gluchy[j]) m[j].przyjmij(p, "m" + std::to_string(i), ms);
    };
    m[i].odpowiedz = [i](const std::string &t, uint8_t w, const std::string &kto) {
      odp = std::to_string(i) + ":" + t + ":" + ODP_TXT[w] + ":" + kto;
      odpowiedzi++;
    };
  }
  sprawdz(!m[0].nadaj(5, "", WIAD_OK, 60, ms), "pusta wiadomosc odrzucona");
  sprawdz(m[0].nadaj(5, "Kompilacja gotowa", WIAD_OK, 60, ms), "nadana");
  sekundy(1);
  sprawdz(widac() == 3, "widac na wszystkich trzech");
  sekundy(60);
  sprawdz(widac() == 3, "zostaje, dopoki nikt nie odpowie");
  m[2].kliknieto(ODP_OK, "m2", ms);
  sprawdz(widac() == 0, "OK na jednym zamyka wszedzie");
  sprawdz(odp == "0:Kompilacja gotowa:ok:m2" && odpowiedzi == 1, "nadawca dostal jedna odpowiedz");
  sekundy(30);
  sprawdz(widac() == 0 && odpowiedzi == 1, "nie wraca, powtorki nie dubluja odpowiedzi");

  m[0].nadaj(6, "Wgrac v0.31?", WIAD_PYTANIE, 60, ms);
  sekundy(1);
  gluchy[2] = true;  // odpowiedź ginie razem z powtórkami
  m[2].kliknieto(ODP_TAK, "m2", ms);
  sekundy(8);
  sprawdz(m[2].widoczne.empty() && m[0].widoczne.size() == 1 && odpowiedzi == 1, "zgubiona odpowiedz: nadawca pyta dalej");
  gluchy[2] = false;
  sekundy(8);
  sprawdz(widac() == 0 && odpowiedzi == 2 && odp == "0:Wgrac v0.31?:tak:m2", "po powrocie sieci odpowiedz dochodzi");

  m[1].nadaj(7, "Reset limitow", WIAD_OK, 60, ms);
  sekundy(1);
  m[0].kliknieto(ODP_POZNIEJ, "m0", ms);
  sekundy(600);
  sprawdz(widac() == 0 && odpowiedzi == 2, "pozniej: cisza przez 10 minut");
  sekundy(310);
  sprawdz(widac() == 3, "po 15 minutach wraca na wszystkie");
  m[1].kliknieto(ODP_OK, "m1", ms);
  sprawdz(widac() == 0 && odpowiedzi == 3 && odp == "1:Reset limitow:ok:m1", "odpowiedz na samym nadawcy");

  m[0].nadaj(8, "Krotka", WIAD_OK, 2, ms);
  sekundy(60);
  sprawdz(widac() == 3, "wazna 2 minuty");
  sekundy(61);
  sprawdz(widac() == 0 && odp == "0:Krotka:brak:", "po czasie znika, nadawca zglasza brak");

  gluchy[1] = true;
  m[0].nadaj(9, "Pierwsza", WIAD_OK, 60, ms);
  m[0].nadaj(10, "Druga", WIAD_OK, 60, ms);
  sekundy(2);
  sprawdz(m[2].widoczne.size() == 2 && m[2].widoczne[0].tekst == "Pierwsza", "dwie naraz, po kolei");
  gluchy[1] = false;
  sekundy(6);
  sprawdz(m[1].widoczne.size() == 2, "modul wlaczony pozniej tez je dostaje");
  gluchy[0] = true;
  sekundy(25);
  sprawdz(m[1].widoczne.empty() && m[2].widoczne.empty(), "nadawca zniknal: okna znikaja same");
  puts("Wszystko OK");
}
