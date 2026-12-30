// Test ponawiania aktualizacji ze strony (nowosci.h).
//   g++ -std=c++17 -Wall -I firmware/moduly -o test_nowosci narzedzia/test_nowosci.cpp && ./test_nowosci
#include <cstdlib>
#define NOWOSCI_SAMA_LOGIKA
#include "../firmware/moduly/nowosci.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  sprawdz(wersja_nowsza("0.56", "0.55") && !wersja_nowsza("0.55", "0.56") && !wersja_nowsza("0.56", "0.56"), "numer programu");
  sprawdz(wersja_nowsza("0.100", "0.99") && wersja_nowsza("1.0", "0.99"), "porownanie liczb, nie napisow");
  sprawdz(wersja_nowsza("0.56-43.07", "0.55-43.09") && wersja_nowsza("0.56-43.08", "0.56-43.07") && !wersja_nowsza("0.56-43.07", "0.56-43.07"), "dopisek plytki");
  ProbyAktualizacji p;
  uint32_t ms = 12000;
  sprawdz(p.za("0.57", ms) == 0, "nowa wersja od razu");
  p.proba("0.57", ms);
  sprawdz(p.ile("0.57") == 1 && p.za("0.57", ms) == 600, "druga proba po 10 minutach");
  ms += 600000;
  sprawdz(p.za("0.57", ms) == 0, "minelo 10 minut");
  p.proba("0.57", ms);
  sprawdz(p.za("0.57", ms) == 3600, "trzecia po godzinie");
  p.proba("0.57", ms), sprawdz(p.za("0.57", ms) == 6 * 3600, "czwarta po 6 godzinach");
  for (int i = 0; i < 20; i++) p.proba("0.57", ms);
  sprawdz(p.za("0.57", ms) == 24 * 3600, "dalej raz na dobe");
  sprawdz(p.za("0.58", ms) == 0 && p.ile("0.58") == 0, "nowsza wersja zaczyna od zera");
  ProbyAktualizacji q;  // restart: liczba prob z pamieci, czas od startu
  q.z = p.z;
  sprawdz(q.za("0.57", 12000) > 23 * 3600, "po restarcie nie wgrywa w kolko");
  ms = 0xFFFFFFFFu - 1000, p.proba("0.59", ms);
  sprawdz(p.za("0.59", ms + 601000) == 0 && p.za("0.59", ms + 300000) == 300, "przepelnienie zegara");
  Pogloski g;
  sprawdz(!g.sprawdzic("0.67", "0.66", 1000), "wylaczone: wiadomosci od modulow bez znaczenia");
  g.wl = true;
  sprawdz(g.sprawdzic("0.67", "0.66", 1000) && !g.sprawdzic("0.67", "0.66", 1200), "ta sama wiadomosc drugi raz nic nie robi");
  sprawdz(!g.sprawdzic("0.68", "0.66", 60000) && g.sprawdzic("0.68", "0.66", 1802000), "najwyzej jedno sprawdzenie na pol godziny");
  sprawdz(!g.sprawdzic("0.66", "0.66", 9000000) && !g.sprawdzic("0.5", "0.66", 9000000) && !g.sprawdzic("abc", "0.66", 9000000), "starsza, taka sama i smieci");
  sprawdz(!kiedy_pytac(0, true, 30000) && kiedy_pytac(0, true, 91000), "pierwsze sprawdzenie dopiero 90 s po starcie");
  sprawdz(!kiedy_pytac(91000, false, 91000 + 3600000) && kiedy_pytac(91000, false, 91000 + 6 * 3600000 + 1), "potem co 6 godzin");
  sprawdz(!kiedy_pytac(91000, true, 91000 + 600000) && kiedy_pytac(91000, true, 91000 + 900001), "po nieudanym co 15 minut");
  sprawdz(ram_na_strone(45000, 0) && !ram_na_strone(40000, 0) && ram_na_strone(40000, 700000), "sprawdzenie strony czeka na zapas RAM-u");
  sprawdz(!ram_na_strone(30000, 7000000) && ram_na_strone(30000, 7300000), "po 2 godzinach pyta mimo malego RAM-u");
  PytanieAkt y;
  sprawdz(!y.czeka(1000, 0), "bez pytania automat dziala jak dotad");
  y.zadaj(1000);
  sprawdz(y.czeka(1500, 100) && y.czeka(1000 + 3600000, 5000), "pytanie zostaje, gdy ktos uzywa ekranu");
  sprawdz(y.czeka(500000, 900000) && !y.czeka(700000, 650000), "bez odpowiedzi wraca automat po 10 minutach");
  y.zadaj(1000), y.pozniej(2000);
  sprawdz(!y.pyta && y.czeka(2000 + 5 * 3600000, 9000000) && !y.czeka(2002 + 6 * 3600000, 0), "pozniej = 6 godzin");
  const std::string z = "v0.94: Aktualizacje: opis\nWyjscia\nv0.93: Wejscia\nv0.92: LCD\n#en\nv0.94: Updates\nv0.93: Inputs";
  sprawdz(zmiany_od(z, "0.92", false) == "v0.94\nAktualizacje: opis\nWyjscia\nv0.93\nWejscia\n", "zmiany od naszej wersji do nowej");
  sprawdz(zmiany_od(z, "0.93-35r.01", true) == "v0.94\nUpdates\n", "to samo po angielsku");
  sprawdz(zmiany_od(z, "0.94", false).empty() && zmiany_od("Bociek 0.94", "0.90", false).empty() && zmiany_od("", "0.90", true).empty(), "ta sama wersja, dawny opis i brak opisu: nic");
  sprawdz(wersja_nowsza("0.94", "0.93.2") && wersja_nowsza("0.93.2", "0.93"), "numery prob: 0.93 < 0.93.2 < 0.94");
  puts("Wszystko OK");
}
