// Test pilotów 433 MHz i ich menu na LCD (firmware/czujniki/piloty.h, lcd_menu.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_piloty narzedzia/test_piloty.cpp && ./test_piloty
#include <cstdlib>
#include "../firmware/czujniki/piloty.h"
using namespace rf433;
static int nr = 0;
static void ma(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static uint32_t ms = 1000;
static std::string w[4];
static void rysuj(bool pokaz = true) {
  piloty.skanuje(ms) ? piloty.ekran(w, ms) : lcd::menu.ekran(w);
  for (auto &x : w) {
    if ((int) x.size() > lcd::SZER) ma(false, ("za dlugi wiersz: " + x).c_str());
    if (pokaz) printf("      |%-20s|\n", x.c_str());
  }
}
static void k(lcd::Klawisz x) {
  ms += 100;
  if (piloty.skanuje(ms)) piloty.przerwij();
  else lcd::menu.klawisz(x, ms);
}
int main() {
  using namespace lcd;
  int zapisow = 0, wykonan = 0, nadan = 0, cel = -1;
  std::string encja;
  piloty.wczytany(false);
  piloty.zegar = [] { return ms; };
  piloty.zapisz = [&](const Piloty::Zapis &) { zapisow++; };
  piloty.wykonaj = [&](const Przycisk &p) { wykonan++, cel = p.cel, encja = p.encja; };
  piloty.nadaj = [&](const Kod &) { nadan++; };
  piloty.cele = {C_NIC, 4, 5, C_WIETRZENIE};
  menu.strony.push_back({"", [] { return std::vector<std::string>{"glowna"}; }, {}});
  menu.strony.push_back({"Piloty: srodek", [] { return std::vector<std::string>{"dziennik"}; }, [] { piloty.lista(); }});
  menu.opcje.push_back({"Opcja", {}, {}, [] {}, {}});
  menu.serwis.push_back({"Serwis", {}, {}, [] {}, {}});
  Kod a, b;
  a.kod = 16777215, a.bity = 24, a.protokol = 1;
  b.kod = 12345, b.bity = 24, b.protokol = 1;
  ma(!piloty.odebrany(a, ms) && !wykonan, "obcy kod niczego nie robi");
  k(PRAWO), k(SRODEK), rysuj();
  k(SRODEK), rysuj();
  ma(piloty.skanuje(ms), "skanowanie trwa");
  k(LEWO);
  ma(!piloty.skanuje(ms), "klawisz przerywa skanowanie");
  k(SRODEK);
  ma(piloty.odebrany(a, ms) && !wykonan && piloty.ile() == 1, "nowy przycisk zapisany i nic nie uruchomil");
  rysuj();
  k(SRODEK), k(GORA), k(SRODEK);
  ma(piloty.nazwa(a) == "Lampa", "nazwa z listy");
  k(DOL), k(SRODEK), k(GORA), k(GORA), rysuj(), k(LEWO);
  ma(piloty.z.p[0].cel == C_NIC, "porzucona zmiana wraca");
  k(SRODEK), k(GORA), k(SRODEK), rysuj();
  ma(piloty.odebrany(a, ms) && wykonan == 1 && cel == 4, "pilot przelacza wyjscie 4");
  k(DOL), k(SRODEK);
  ma(wykonan == 2, "Sprobuj");
  k(DOL), k(SRODEK);
  ma(nadan == 1, "Nadaj");
  k(DOL), k(SRODEK), k(DOL), k(SRODEK), rysuj();
  k(DOL), k(SRODEK), rysuj(), k(LEWO);
  ma(piloty.ile() == 1, "usuwanie z pytaniem");
  k(LEWO), rysuj();
  k(DOL), k(SRODEK), k(GORA), k(SRODEK), k(DOL), k(SRODEK), rysuj();
  ma(piloty.ile() == 0, "usuniety");
  k(LEWO), rysuj();
  ma(w[0].find("Piloty: srodek") == 0, "powrot na strone");
  ma(piloty.ustaw(b, "Światło żółte", "light.salon") && piloty.nazwa(b) == "Swiatlo zolte", "zapis z Home Assistanta bez ogonkow");
  piloty.odebrany(b, ms);
  ma(cel == C_ENCJA && encja == "light.salon", "encja Home Assistanta");
  ma(!piloty.ustaw(b, "", "wyjscie 1") && !piloty.ustaw(b, "", "zla encja.") && piloty.z.p[0].cel == C_ENCJA, "zajete wyjscie i zla encja odrzucone");
  ma(piloty.ustaw(b, "", "wietrzenie") && piloty.nazwa(b) == "Swiatlo zolte", "zmiana celu zostawia nazwe");
  k(SRODEK), k(SRODEK), ms += 31000;
  ma(!piloty.skanuje(ms) && !piloty.odebrany(a, ms), "po 30 s skanowanie konczy sie samo");
  ms += 61000, menu.tick(ms), rysuj();
  ma(w[0].find("Piloty: srodek") == 0, "po minucie menu zamyka sie samo");
  k(SRODEK), k(SERWIS), rysuj();
  ma(w[0] == "SERWIS", "menu serwisowe z podmenu");
  k(LEWO);
  for (int i = 0; i < 40; i++) {
    Kod c = a;
    c.kod = 100 + i;
    piloty.ustaw(c, "Bardzo dluga nazwa przycisku", "");
  }
  ma(piloty.ile() == Piloty::ILE && !piloty.ustaw(a, "x", ""), "pelna lista nie przyjmuje nowych");
  k(PRAWO), k(SRODEK), rysuj();
  k(GORA), k(SRODEK), rysuj();
  a.kod = ~0ull, a.bity = 64, a.protokol = 8;
  piloty.usun(b), piloty.ustaw(a, "", ""), menu.klawisz(LEWO, ms), k(DOL), k(SRODEK);
  for (int i = 0; i < 6; i++) k(DOL), rysuj(i == 4);
  ma(zapisow > 0, "zapisy byly");
  puts("Wszystko dobrze");
}
