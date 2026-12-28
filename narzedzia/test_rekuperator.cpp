// Test pracy awaryjnej rekuperatora (firmware/czujniki/rek_siec.h), na komputerze:
//   g++ -std=c++17 -Wall -I narzedzia/zaslepki -o test_rekuperator narzedzia/test_rekuperator.cpp && ./test_rekuperator
#include <cstdio>
#include <cstdlib>
#include <memory>
#include "../firmware/czujniki/rek_siec.h"
using namespace rek_siec;
uint32_t esphome::zegar = 1000;

static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static std::unique_ptr<Rekuperator> r;
static float t[ZRODEL], h[ZRODEL];
static time_t czas = 1798000000;
static bool jest_czas = true;
static void start() {
  r.reset(new Rekuperator());
  r->init(0);
}
static void sek(int n) {
  while (n--) {
    esphome::zegar += 1000;
    czas++;
    r->tick(t, h, jest_czas ? czas : 0, jest_czas);
  }
}
static int tryb() { return r->d.u.tryb; }

int main() {
  setenv("TZ", "UTC", 1);
  for (int i = 0; i < ZRODEL; i++) t[i] = h[i] = NAN;
  start();
  sek(1000);
  sprawdz(!r->alarm(), "czujniki nigdy niepodlaczone to nie awaria");
  // domyślnie: DS1 czerpnia, DS2 nawiew, DHT1 wyciąg, DS3 wyrzut
  t[5] = 5; t[6] = 18; t[1] = 21; h[1] = 50; t[7] = 8;
  sek(60);
  sprawdz(!r->alarm() && r->ostrzezenie().empty(), "wszystko dziala");
  t[6] = NAN;
  sek(240);
  sprawdz(!r->alarm(), "4 minuty bez pomiaru: jeszcze nic");
  sek(70);
  sprawdz(r->ostrzezenie() == "nie dziala czujnik: Nawiew" && tryb() == 0, "czujnik nawiewu: ostrzezenie, bieg bez zmian");
  t[5] = NAN;
  sek(310);
  sprawdz(r->ostrzezenie() == "nie dzialaja czujniki: 2", "dwa czujniki naraz");
  start();
  sek(310);
  sprawdz(r->alarm(), "po restarcie dalej wie, ze czujniki byly");
  r->ustaw_zrodlo(0, 0);
  t[6] = 18;
  sek(2);
  sprawdz(!r->alarm(), "odpiety w ustawieniach i naprawiony: koniec");
  t[7] = -2;
  sek(2);
  sprawdz(r->alarm() && r->ostrzezenie().find("oblodzenia") != std::string::npos, "oblodzenie ostrzega jak dotad");
  t[7] = 8;

  // boost i zepsuty czujnik wilgotności
  r->wykonaj(P_REK_TRYB, 1, 0, "test");
  r->ustaw_boost(true);
  h[1] = 80;
  sek(40);
  sprawdz(r->d.boost && tryb() == 3, "boost: bieg 3");
  start();
  sprawdz(tryb() == 1, "zanik pradu w trakcie boost: wraca bieg 1, nie 3");
  sek(40);
  sprawdz(tryb() == 3, "boost wlacza sie znowu");
  h[1] = t[1] = NAN;
  sek(200);
  sprawdz(tryb() == 3, "chwilowy brak pomiaru nie konczy boost");
  sek(140);
  sprawdz(!r->d.boost && tryb() == 1, "brak wilgotnosci 5 min: koniec boost, bieg 1");
  h[1] = 50; t[1] = 21;
  r->ustaw_boost(false);

  // wietrzenie i zanik prądu
  r->wykonaj(P_REK_WIETRZ, 3, 0, "test");
  sek(60);
  sprawdz(tryb() == 3 && r->d.u.ost_bieg == 1, "wietrzenie: bieg 3, ostatni bieg dalej 1");
  start();
  sek(5);
  sprawdz(tryb() == 1, "zanik pradu w trakcie wietrzenia: wraca bieg 1");

  // harmonogram bez godziny
  r->wykonaj(P_REK_TRYB, TRYB_OFF, 0, "test");
  sek(20);
  jest_czas = false;
  start();
  sek(2000);
  sprawdz(tryb() == TRYB_OFF && !r->alarm(), "reczne OFF bez harmonogramu zostaje OFF");
  r->ustaw_awaryjny(1);
  r->wykonaj(P_REK_HARM_WL, 1, 0, "test");
  sek(20);
  start();
  sek(880);
  sprawdz(tryb() == TRYB_OFF, "harmonogram czeka 15 minut na godzine");
  sek(30);
  sprawdz(tryb() == 1 && r->ostrzezenie() == "brak godziny, harmonogram stoi", "brak godziny: bieg awaryjny");
  r->wykonaj(P_REK_TRYB, 2, 0, "test");
  sek(100);
  sprawdz(tryb() == 2, "reczna zmiana w pracy awaryjnej zostaje");
  czas = 1798000000 / 86400 * 86400 + 9 * 3600;  // 9:00, w harmonogramie bieg 1 od 8:00
  jest_czas = true;
  sek(35);
  sprawdz(tryb() == 1 && !r->alarm(), "wrocila godzina: harmonogram przejmuje");
  jest_czas = false;
  r->ustaw_awaryjny(AWAR_BEZ_ZMIAN);
  sek(1000);
  sprawdz(r->alarm() && tryb() == 1, "\"Bez zmian\": tylko ostrzezenie");
  jest_czas = true;
  sek(2);

  // przekaźniki na ekspanderze i "Rozumiem"
  bool ok = true;
  r->przekazniki_ok = [&] { return ok; };
  ok = false;
  sek(20);
  sprawdz(!r->alarm(), "chwilowy blad przekaznikow: nic");
  sek(10);
  sprawdz(r->alarm() && !r->d.ekspander, "przekazniki nie odpowiadaja");
  ok = true;
  sek(1);
  sprawdz(!r->alarm() && r->d.ekspander, "przekazniki wrocily");
  bool krotkie = true;
  for (const char *x : {"ekspander przekaznikow nie odpowiada", "brak godziny, harmonogram stoi", "nie dziala czujnik: Czerpnia"})
    krotkie &= strlen(x) <= 41;
  sprawdz(krotkie, "teksty mieszcza sie w ogloszeniu");
  {
    using namespace rek_siec;
    RekUst u{};
    memset(u.harm_tryb, -1, sizeof(u.harm_tryb));
    sprawdz(harm_tekst(u) == "-", "pusty harmonogram");
    sprawdz(harm_z_tekstu("22:00 1, 6:30 2;16:05 off , 8:00 Auto", u) && harm_tekst(u) == "06:30 2, 08:00 A, 16:05 OFF, 22:00 1", "harmonogram z tekstu");
    int od, n, nt;
    sprawdz(harm_teraz(u, 100, od, n, nt) == 1 && harm_teraz(u, 400, od, n, nt) == 2 && harm_teraz(u, 970, od, n, nt) == 4, "harmonogram dziala przez polnoc");
    const std::string byl = harm_tekst(u);
    bool odrzucone = true;
    for (const char *z : {"", "24:00 1", "12:60 1", "12:00", "12:00 4", "12:00 11", "12 1", "abc", "8:00 1, 8:00 2", "8:00 1 x", "123:00 1", "8:00 offx",
                          "1:00 1,2:00 1,3:00 1,4:00 1,5:00 1,6:00 1,7:00 1"})
      if (harm_z_tekstu(z, u) || harm_tekst(u) != byl) odrzucone = false, printf("przyjete: '%s'\n", z);
    sprawdz(odrzucone, "zle wpisy odrzucone, stary zostaje");
    sprawdz(harm_z_tekstu(byl, u) && harm_tekst(u) == byl, "odczyt = zapis");
    sprawdz(harm_z_tekstu("-", u) && harm_tekst(u) == "-", "kasowanie");
  }
  puts("Wszystko OK");
}
