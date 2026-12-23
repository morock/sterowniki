// Test raportu dnia (firmware/moduly/raport.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_raport narzedzia/test_raport.cpp && ./test_raport
#include <cstdlib>
#include "../firmware/moduly/raport.h"
using namespace kolaj;
static int nr = 0;
static void ma(const std::string &jest, const std::string &ma_byc) {
  printf("%2d %s %s\n", ++nr, jest == ma_byc ? "OK  " : "BLAD", jest.c_str());
  if (jest != ma_byc) printf("        mialo byc: %s\n", ma_byc.c_str()), exit(1);
}
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  setenv("TZ", "CET-1", 1);
  tzset();
  const time_t sr7 = 1798005600;  // środa 23.12.2026 7:00
  DaneRaportu d;
  ma(raport_tekst(d, sr7), "");
  d.noc_kg = 2.9f, d.dwor = -6.2f, d.min = -8, d.max = -2, d.niebo = "snieg", d.zostalo_kg = 38, d.dni = 2.9f;
  ma(raport_tekst(d, sr7), "W nocy 2,9 kg wegla. Na dworze -6 st., dzis od -8 do -2, snieg. Dosyp do piatku (zostalo 38 kg).");
  sprawdz(raport_tekst(d, sr7).size() < 160, "miesci sie w wiadomosci");
  d.dni = 0.8f, d.zostalo_kg = 9.4f;
  ma(raport_tekst(d, sr7), "W nocy 2,9 kg wegla. Na dworze -6 st., dzis od -8 do -2, snieg. Dosyp wegla dzis (zostalo 9,4 kg).");
  d.dni = 0;
  sprawdz(raport_tekst(d, sr7).find("Dosyp wegla dzis") != std::string::npos, "pusty zasobnik = dzis");
  d = {};
  d.dni = 12.3f, d.dwor = -0.3f;
  ma(raport_tekst(d, sr7), "Na dworze 0 st. Wegla na 12 dni.");
  Raport r;
  sprawdz(r.pora(sr7), "7:00 - pora");
  sprawdz(!r.pora(sr7 - 60), "6:59 - jeszcze nie");
  sprawdz(!r.pora(sr7 + 3 * 3600), "10:00 - juz nie");
  sprawdz(!r.pora(0), "bez godziny nic");
  r.wyslany(sr7);
  sprawdz(!r.pora(sr7 + 60) && r.pora(sr7 + 86400), "raz dziennie, jutro znowu");
  r.u.godz = 0;
  sprawdz(!r.pora(sr7 + 86400), "wylaczony");
}
