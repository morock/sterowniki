// Test dziennika na stronach we flashu (firmware/moduly/strony.h):
//   g++ -std=c++17 -Wall -I narzedzia/zaslepki -I firmware/moduly narzedzia/test_dziennik.cpp -o test_dziennik && ./test_dziennik
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include "strony.h"
uint32_t esphome::zegar = 1000;
using namespace pogoda;
static int nr = 0;
static void ma(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static void pisz(Strony &s, const std::string &t, time_t czas = 1800000000, bool na_sd = false) {
  Wpis *w = s.nowy();
  strncpy(w->tekst, t.c_str(), sizeof(w->tekst) - 1);
  w->czas = czas, w->ms = esphome::zegar, w->na_sd = na_sd;
  if (s.pelna()) s.zapisz();
}
static std::string czytaj(Strony &s) {
  std::string x;
  s.od_najnowszych([&](const Wpis &w, bool) { return x += w.tekst + std::string(" "), true; });
  return x;
}
static std::string kolejno(int od, int ile) {
  std::string x;
  for (int i = 0; i < ile; i++) x += std::to_string(od - i) + " ";
  return x;
}
int main() {
  {
    Strony s;
    ma(s.ile() == 0 && czytaj(s).empty() && !s.zastane(), "pusty");
    for (int i = 1; i <= 20; i++) pisz(s, std::to_string(i));
    ma(czytaj(s) == kolejno(20, 20) && s.ile() == 20, "20 wpisow od najnowszego");
    for (int i = 21; i <= 300; i++) pisz(s, std::to_string(i));
    ma(s.ile() == 124 && czytaj(s) == kolejno(300, 124), "zostaja ostatnie strony");
    s.zapisz();
  }
  {
    Strony s;
    ma(s.ile() == 124 && s.zastane() && czytaj(s) == kolejno(300, 124), "po restarcie to samo");
    pisz(s, "301");
    ma(czytaj(s) == kolejno(301, 125), "dopisuje dalej na tej samej stronie");
  }
  {
    Strony s;
    ma(czytaj(s) == kolejno(300, 124), "bez zapisu ginie tylko koncowka");
    esphome::zegar = 5000;
    pisz(s, "301");
    s.zapisz_po(3600000);
    ma(czytaj(*std::make_unique<Strony>()) == kolejno(300, 124), "nie zapisuje po kazdym wpisie");
    esphome::zegar += 3600000;
    s.zapisz_po(3600000);
    ma(czytaj(*std::make_unique<Strony>()) == kolejno(301, 125), "zapis po godzinie");
  }
  {  // zegar nieznany po starcie: 12 wpisów, czyli też na zapisanej stronie
    nvs_dane.clear();
    Strony s;
    for (int i = 1; i <= 12; i++) esphome::zegar = i * 1000, pisz(s, std::to_string(i), 0);
    int bez = 0;
    s.od_najnowszych([&](const Wpis &w, bool teraz) { return bez += !w.czas && teraz, true; });
    ma(bez == 12, "wpisy sprzed synchronizacji");
    std::string karta;
    auto na_karte = [&](Strony::Strona &x) {
      for (uint32_t i = 0; i < x.ile; i++)
        if (Strony::na_sd_gotowy(x.w[i])) karta += x.w[i].tekst + std::string(" "), x.w[i].na_sd = true;
      return !Strony::bez_czasu(x);
    };
    s.na_karte(na_karte);
    ma(karta.empty(), "bez czasu nie ida na karte");
    s.ustal_czas(1800000000);
    bool dobre = true;
    int k = 12;
    s.od_najnowszych([&](const Wpis &w, bool) { return dobre &= w.czas == 1800000000 + k--, true; });
    ma(dobre && k == 0, "czas uzupelniony takze we flashu");
    s.na_karte([](Strony::Strona &) { return false; });
    ma(karta.empty(), "nieudany zapis na karte");
    s.na_karte(na_karte), s.na_karte(na_karte);
    ma(karta == "1 2 3 4 5 6 7 8 9 10 11 12 ", "na karte po kolei i raz");
    s.zapisz();
    Strony n;
    n.na_karte(na_karte);
    ma(karta.size() == 27, "po restarcie nie dopisuje drugi raz");
  }
  {  // wpisy bez czasu z poprzedniego uruchomienia
    nvs_dane.clear();
    Strony *a = new Strony;
    for (int i = 1; i <= 10; i++) pisz(*a, std::to_string(i), 0);
    a->zapisz();
    Strony b;
    b.ustal_czas(1800000000);
    int zle = 0, ile = 0;
    b.od_najnowszych([&](const Wpis &w, bool teraz) { return ile++, zle += w.czas > 1 || (!w.czas && teraz), true; });
    ma(ile == 10 && !zle, "nie dostaja zmyslonej godziny");
  }
  for (int stare : {4, 8}) {  // zapis sprzed v0.52: 4 albo 8 stron
    nvs_dane.clear();
    for (uint32_t nr = 30 - stare; nr < 30; nr++) {
      Strony::Strona x{};
      x.znak = 0x445A4E31, x.nr = nr, x.ile = nr == 29 ? 3 : 8;
      for (uint32_t i = 0; i < x.ile; i++) x.w[i].czas = 1800000000, strcpy(x.w[i].tekst, std::to_string(nr * 8 + i).c_str());
      nvs_dane["pogoda_dz"][std::string("s") + char('0' + nr % stare)] = std::string((const char *) &x, sizeof(x));
    }
    Strony s;
    const int ile = (stare - 1) * 8 + 3;
    ma(czytaj(s) == kolejno(29 * 8 + 2, ile) && s.ile() == ile && (int) nvs_dane["pogoda_dz"].size() == stare, "stary dziennik przechodzi w calosci");
    pisz(s, "235");
    s.zapisz();
    Strony n;
    ma(czytaj(n) == kolejno(235, ile + 1), "i jest pisany dalej");
  }
  {  // flash nie przyjmuje zapisu, potem śmieci we flashu
    nvs_zepsute = true;
    Strony s;
    for (int i = 0; i < 50; i++) pisz(s, "x");
    ma(!czytaj(s).empty(), "pelny flash nie zatrzymuje dziennika");
    nvs_zepsute = false;
    for (auto &x : nvs_dane["pogoda_dz"]) x.second.assign(x.second.size(), '\xff');
    Strony z;
    ma(czytaj(z).empty() && !z.zastane(), "smieci we flashu sa pomijane");
    pisz(z, "1");
    ma(czytaj(z) == "1 ", "i nadpisywane");
  }
  puts("Wszystko dobrze");
}
