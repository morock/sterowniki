// Test układu kafelków (kafelki.h) i raportu z czujników (praca_czujnikow.h).
//   g++ -std=c++17 -Wall -I firmware/moduly -o /tmp/t narzedzia/test_kafelki.cpp && /tmp/t
#define KAFELKI_SAMA_LOGIKA
#include "../firmware/moduly/kafelki.h"
#include "../firmware/moduly/praca_czujnikow.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static uint32_t ms = 5000;
static int zapisow = 0;
// n sekund; co 10 s odczyt czujnika i, chyba że f odda NAN
template<class F> static void jedz(PracaCzujnikow &p, int i, int n, F f, int co = 10) {
  for (int s = 0; s < n; s++) {
    ms += 1000, p.tick(ms);
    if (ms / 1000 % co == 0) { const float x = f(s); if (!std::isnan(x)) p.dobry(i, x); }
  }
}
int main() {
  Kafle k;
  sprawdz(!k.wlasny() && !k.przelacz(0), "bez zmian: uklad sam");
  const uint8_t teraz[3] = {0, KF_DWOR, KF_CIS};
  k.zacznij(teraz, 3);
  sprawdz(k.z.ile == KF_ILE && k.widocznych() == 3 && k.nr(1) == KF_DWOR && k.napraw(), "pierwsza zmiana zaczyna od tego, co widac");
  sprawdz(k.przelacz(KF_BIEG) && !k.przelacz(KF_CO2) && k.widocznych() == 4, "najwyzej 4 kafelki");
  sprawdz(k.przelacz(KF_DWOR) && k.przelacz(KF_CO2), "ukryty zwalnia miejsce");
  auto lista = [](int n) { return n == 0 || n == KF_CIS || n == KF_CO2; };
  sprawdz(k.przesun(KF_CIS, -1, lista) && k.nr(0) == KF_CIS && k.gdzie(0) == 2, "strzalka omija kafelki spoza listy");
  sprawdz(!k.przesun(KF_CIS, -1, lista), "pierwszy wyzej nie pojdzie");
  k.nazwij(KF_CIS, "Barometr bardzo dlugi"), k.nazwij(2, "x");
  sprawdz(std::string(k.nazwa(KF_CIS)) == "Barometr ba" && !*k.nazwa(2), "nazwa najwyzej 11 znakow");
  Kafle b;
  sprawdz(b.z_tekstu(k.tekst().c_str()) && !memcmp(b.z.kol, k.z.kol, KF_ILE), "kopia ustawien tam i z powrotem");
  sprawdz(!b.z_tekstu("1,1,2") && !b.z_tekstu("abc") && !b.z_tekstu("1,2,3") && b.wlasny(), "zly wiersz kopii nic nie zmienia");
  b.z.kol[3] = b.z.kol[2];
  sprawdz(!b.napraw() && !b.wlasny(), "uszkodzony zapis = uklad sam");
  k.automat();
  sprawdz(!k.wlasny() && *k.nazwa(KF_CIS), "Automatycznie zostawia nazwy");

  PracaCzujnikow p;
  p.zapisz = [](uint8_t) { zapisow++; };
  {  // zapis z v0.83 (bez licznikow)
    Kafle s, n;
    s.z_tekstu("1,-3,7,-8,9,-10,-11,12,-2,-4,-5,-6");
    sprawdz(s.wlasny() && s.widocznych() == 4 && s.z.ile == KF_ILE && s.nr(2) == KF_CIS && !s.widac(s.gdzie(KF_LICZ1)), "kopia z karty z v0.83");
    Kafle::Zapis1 o = {};
    o.wersja = 1, o.ile = Kafle::STARYCH;
    for (int i = 0; i < Kafle::STARYCH; i++) o.kol[i] = (Kafle::STARYCH - 1 - i) | (i > 3 ? 128 : 0);
    strcpy(o.nazwa[1], "Ogrod");
    sprawdz(sizeof(o) == 86 && n.z_wersji1(o) && n.widocznych() == 4 && n.nr(0) == KF_CO2 && n.z.ile == KF_ILE && !strcmp(n.nazwa(KF_DWOR), "Ogrod") && !*n.nazwa(KF_LICZ1), "zapis z pamieci z v0.83");
    o.ile = 0;
    sprawdz(n.z_wersji1(o) && !n.wlasny() && !strcmp(n.nazwa(KF_DWOR), "Ogrod"), "v0.83 z ukladem automatycznym");
  }

  auto dobry = [](int s) { return 21.0f + 0.1f * (s / 600 % 5); };
  jedz(p, 0, 3600, dobry);
  PracaWynik w = p.wynik(0);
  sprawdz(w.proc >= 99 && !w.przerwy && !w.skoki && p.ocena(w) == p.OK && zapisow == 1, "godzina bez klopotow");
  jedz(p, 0, 3600, [&](int s) { return s / 10 % 25 == 0 ? NAN : dobry(s); });
  w = p.wynik(0);
  sprawdz(w.proc >= 96 && w.proc < 100 && !w.przerwy && p.ocena(w) == p.OK, "pojedyncze braki DHT22 to nie przerwa");
  jedz(p, 0, 100, [](int) { return NAN; });
  sprawdz(!p.wynik(0).milczy && p.wynik(0).przerwy == 1, "przerwa liczona od minuty");
  jedz(p, 0, 700, [](int) { return NAN; });
  w = p.wynik(0);
  sprawdz(w.milczy && w.przerwy == 1 && w.bez >= 790 && w.bez <= 812 && p.ocena(w) == p.MILCZY_OD, "milczy, dalej jedna przerwa");
  jedz(p, 0, 1200, dobry);
  w = p.wynik(0);
  sprawdz(!w.milczy && w.przerwy == 1 && w.najdl >= 780 && w.najdl <= 812 && p.ocena(w) == p.SPRAWDZ, "wrocil: przerwa 13 min do sprawdzenia");
  sprawdz(p.dziura(0, p.P - 2) || p.dziura(0, p.P - 1), "przerwa na wykresie");
  p.zeruj();
  sprawdz(!p.jest(0) && !p.znane, "od nowa");
  jedz(p, 0, 600, [&](int s) { return s / 10 == 20 ? 35.0f : dobry(s); });
  w = p.wynik(0);
  sprawdz(w.skoki == 1 && w.skok > 13 && w.skok < 15 && p.ocena(w) == p.OK, "zly odczyt to jeden skok");
  jedz(p, 0, 600, [&](int s) { return s / 10 == 20 || s / 10 == 40 ? 35.0f : dobry(s); });
  sprawdz(p.wynik(0).skoki == 3 && p.ocena(p.wynik(0)) == p.SPRAWDZ, "kilka skokow do sprawdzenia");
  p.zeruj();
  jedz(p, 0, 7 * 3600, [](int) { return 21.5f; });
  w = p.wynik(0);
  sprawdz(w.stoi && w.proc >= 99 && p.ocena(w) == p.SPRAWDZ && p.stal(0, p.P - 2) && !p.stal(0, 0), "wartosc stoi od 6 godzin");
  p.wilg(0, 45);
  sprawdz(!p.wynik(0).stoi, "zmienia sie wilgotnosc: czujnik zyje");
  p.zeruj();
  jedz(p, p.CIS, 3600, [](int s) { return 1004 + s / 900 * 0.1f; }, 30);
  w = p.wynik(p.CIS);
  sprawdz(w.proc >= 99 && !w.przerwy && p.ocena(w) == p.OK, "cisnienie co 30 sekund to komplet");
  ms += 3 * 3600000u;  // sen
  jedz(p, p.CIS, 600, [](int s) { return 1005 + s / 300 * 0.1f; }, 30);
  sprawdz(!p.wynik(p.CIS).przerwy && p.wynik(p.CIS).proc >= 98, "sen modulu to nie przerwa czujnika");
  jedz(p, 0, 3600, dobry);
  int a, c, d;
  p.razem(a, c, d);
  sprawdz(a == 2 && c == 0 && d == 1, "podsumowanie: jeden milczy");
  jedz(p, 0, 86400, dobry);
  p.razem(a, c, d);
  sprawdz(a == 1 && !d && p.znane == 1 && p.wynik(0).proc >= 99, "po dobie ciszy czujnik znika z listy");
  PracaCzujnikow r;
  r.znane = 4;
  jedz(r, 0, 200, dobry);
  sprawdz(!r.jest(2), "po starcie czujnik ma 5 minut");
  jedz(r, 0, 200, dobry);
  sprawdz(r.jest(2) && r.wynik(2).milczy && !r.wynik(2).byl, "po restarcie widac, ze sie nie odezwal");
  ms = 0xFFFFFFFFu - 100000;
  PracaCzujnikow q;
  jedz(q, 1, 600, dobry);
  sprawdz(q.wynik(1).proc >= 98 && !q.wynik(1).przerwy, "przepelnienie zegara");
  puts("Wszystko OK");
}
