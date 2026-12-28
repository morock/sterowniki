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
  {
    // 5 biegów z OpenTherm; własna lista zachowuje przepływy pod nowymi numerami
    r->wykonaj(P_REK_HARM_WL, 0, 0, "test");
    r->wykonaj(P_REK_TRYB, 1, 0, "test");
    r->ustaw_boost(false);
    r->ustaw_harmonogram("08:00 1, 14:00 2, 17:30 3, 20:00 OFF", "test");
    r->zapisz();
    auto start5 = [&] { r.reset(new Rekuperator()); r->biegow = 5; r->init(0); };
    start5();
    sprawdz(tryb() == 1 && r->przeplyw() == 40, "bieg 1 zostaje i ma 40 m3/h");
    sprawdz(harm_tekst(r->d.u) == "08:00 2, 14:00 3, 17:30 5, 20:00 OFF", "harmonogram: te same przeplywy pod nowymi numerami");
    const int P[7] = {70, 40, 70, 100, 0, 130, 160};
    bool dobre = true;
    for (int i = 0; i < 7; i++) dobre &= r->wykonaj(P_REK_TRYB, i, 0, "test") && r->przeplyw() == P[i] && tryb() == i;
    sprawdz(dobre && !r->wykonaj(P_REK_TRYB, 7, 0, "test"), "tryby 0-6 i ich przeplywy");
    r->wykonaj(P_REK_TRYB, 2, 0, "test");
    r->wykonaj(P_REK_WIETRZ, 3, 0, "test");
    sprawdz(r->przeplyw() == 130 && r->skrot().rfind("wietrzenie 4", 0) == 0, "wietrzenie: bieg 4");
    r->wykonaj(P_REK_WIETRZ, 3, 0, "test");
    sprawdz(tryb() == 2, "po wietrzeniu poprzedni bieg");
    r->ustaw_boost(true);
    t[1] = 21; h[1] = 90;
    sek(60);
    sprawdz(r->d.boost && r->przeplyw() == 130, "boost: bieg 4");
    r->ustaw_boost(false);
    sek(60);
    r->wykonaj(P_REK_PRZEPLYW, 150, 4, "test");
    sprawdz(!r->wykonaj(P_REK_PRZEPLYW, 30, 0, "test") && !r->wykonaj(P_REK_PRZEPLYW, 200, 0, "test") && r->m3h_biegu(5) == 150, "przeplyw biegu 5 z sieci, zakres 40-180");
    r->wykonaj(P_REK_TRYB, 6, 0, "test");
    r->zapisz();
    start5();
    sprawdz(tryb() == 6 && r->przeplyw() == 150 && harm_tekst(r->d.u) == "08:00 2, 14:00 3, 17:30 5, 20:00 OFF", "po restarcie wszystko zostaje");
    sprawdz(!harm_z_tekstu("8:00 4", r->d.u) && harm_z_tekstu("8:00 4", r->d.u, 5), "biegi 4 i 5 tylko z OpenTherm");
  }
  puts("Wszystko OK");
}
