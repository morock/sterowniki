// Test wejść z nazwami (firmware/moduly/we_lista.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_we narzedzia/test_wejscia_i2c.cpp && ./test_we
#include <cstdio>
#include <cstdlib>
#include "../firmware/moduly/we_lista.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  uint8_t b[UW_ODCZYT];
  auto wzor = [&](int okres, const uint8_t *w, int od = 0) { for (int i = 0; i < UW_ODCZYT; i++) b[i] = w[(i + od) % okres]; };
  const uint8_t jeden[1] = {0xF7}, dwa[2] = {0xFF, 0x7F};
  uint8_t mcp[22] = {0xFF, 0xFF};
  mcp[18] = 0x12, mcp[19] = 0x34;
  wzor(1, jeden);
  sprawdz(uklad_we(b) == UW_PCF8574, "PCF8574: ciagle ten sam bajt");
  wzor(2, dwa);
  sprawdz(uklad_we(b) == UW_PCF8575, "PCF8575: dwa bajty na zmiane");
  bool ok = true;
  for (int od = 0; od < 22; od++) wzor(22, mcp, od), ok &= uklad_we(b) == UW_MCP;
  sprawdz(ok, "MCP23017 z kazdego miejsca, w ktorym stoi");
  wzor(1, jeden), b[9] = 0;
  sprawdz(uklad_we(b) == UW_BRAK, "zaklocony odczyt = nie wiadomo");
  sprawdz(noga_txt(UW_PCF8574, 3) == "P3" && noga_txt(UW_PCF8575, 12) == "P14" && noga_txt(UW_MCP, 0) == "A0" && noga_txt(UW_MCP, 15) == "B7", "nazwy nog jak na plytkach");

  WejLista l;
  const WejLista::Uklad P{UW_PCF8574, 27, 22, 0x20}, M{UW_MCP, 27, 22, 0x21}, X{UW_PCF8574, 27, 22, 0x22}, I{UW_PIN, 35, 0, 0};
  const int d = l.dodaj(P, 0, WR_DRZWI), d2 = l.dodaj(P, 1, WR_DRZWI), r = l.dodaj(M, 14, WR_RUCH), p = l.dodaj(P, 7, WR_PRZYCISK);
  sprawdz(d == 0 && d2 == 1 && r == 2 && p == 3 && l.ile() == 4 && l.nogi(0) == 0x83 && l.nogi(1) == 0x4000, "dodawanie, dwa uklady");
  sprawdz(!strcmp(l.z.w[d].nazwa, "Drzwi") && !strcmp(l.z.w[d2].nazwa, "Drzwi 2"), "nazwy sie nie powtarzaja");
  sprawdz(l.dodaj(P, 0, WR_OKNO) < 0 && l.dodaj(P, 8, WR_OKNO) < 0 && l.dodaj(M, 7, WR_OKNO) < 0, "zajeta noga i zle nogi odrzucone");
  const int c = l.dodaj(I, 0, WR_RUCH);
  sprawdz(c == 4 && noga_txt(UW_PIN, 0) == "IO35" && l.dodaj(I, 0, WR_RUCH) < 0 && l.dodaj(X, 0, WR_OKNO) < 0, "czujnik ruchu wprost na IO35, czwarty uklad odrzucony");
  l.usun(c);
  l.dodaj(I, 0, WR_RUCH);
  bool pie = false;
  sprawdz(l.krok(d, false, 1000, pie) == -1 && l.krok(d, false, 1300, pie) == 0 && pie, "pierwszy stan po starcie jest oznaczony");
  sprawdz(l.krok(d, true, 1400, pie) == -1 && l.krok(d, false, 1500, pie) == -1 && l.krok(d, true, 1600, pie) == -1 && l.krok(d, true, 1800, pie) == -1 && l.krok(d, true, 1900, pie) == 1 && !pie,
          "drgania stykow pominiete, otwarcie po 0,3 s");
  sprawdz(!strcmp(l.stan_txt(d), "otwarte") && !strcmp(l.stan_txt(r), "--"), "opis stanu");
  l.krok(p, true, 5000, pie);
  sprawdz(l.stan[p] == 0 && l.krok(p, false, 5100, pie) == 1 && l.krok(p, true, 5200, pie) == 0, "krotkie nacisniecie przycisku zlapane");
  l.nazwij(d, "Garaz");
  l.ustaw_rodzaj(d, WR_ZALANIE);
  sprawdz(!strcmp(l.z.w[d].nazwa, "Garaz") && l.z.w[d].flagi == WF_KOMUNIKAT && l.stan[d] == -1, "wlasna nazwa zostaje przy zmianie rodzaju");
  l.ustaw_rodzaj(d2, WR_OKNO);
  sprawdz(!strcmp(l.z.w[d2].nazwa, "Okno"), "nazwa domyslna idzie za rodzajem");
  l.nazwij(d, "bardzo dluga nazwa");
  sprawdz(strlen(l.z.w[d].nazwa) == 11 && l.poprawny(), "dluga nazwa obcieta");
  l.usun(r);
  sprawdz(!l.z.uk[1].rodzaj && l.z.uk[0].rodzaj && l.z.uk[2].rodzaj && l.dodaj(X, 2, WR_INNE) == r, "po ostatnim wejsciu uklad sie zwalnia");
  for (int n = 0; n < 8; n++) l.dodaj(P, n, WR_INNE);
  sprawdz(l.ile() == 8 && l.poprawny(), "najwyzej 8 wejsc");
  l.z.w[0].noga = 9;
  sprawdz(!l.poprawny(), "zepsuty zapis odrzucony");
  puts("wszystko dobrze");
}
