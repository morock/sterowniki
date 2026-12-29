// Strony OLED i testy KC868-A6 (firmware/czujniki/oled_a6.h) bez płytki:
// g++ -std=c++17 -Wall -I firmware/czujniki narzedzia/test_oled_a6.cpp -o /tmp/t && /tmp/t [plik z opisem stron]
#include "oled_a6.h"
#include <vector>
using namespace a6;
static int zle = 0;
static void ok(bool w, const char *o) { printf("%s %s\n", w ? "OK  " : "BLAD", o); zle += !w; }
struct Opis {
  FILE *f;
  void lewo(int x, int y, const std::string &s) { fprintf(f, "L\t%d\t%d\t%s\n", x, y, s.c_str()); }
  void prawo(int x, int y, const std::string &s) { fprintf(f, "P\t%d\t%d\t%s\n", x, y, s.c_str()); }
  void duzy(int x, int y, const std::string &s) { fprintf(f, "D\t%d\t%d\t%s\n", x, y, s.c_str()); }
  void pole(int x, int y, int sz, int w, const std::string &s, bool p) { fprintf(f, "B\t%d\t%d\t%s\t%d\t%d\t%d\n", x, y, s.c_str(), sz, w, p); }
};
int main(int argc, char **argv) {
  Ekrany e;
  Dane d;
  bool p[7] = {}, wolno = false, serwa = false, dwa = false, ruszony[7] = {};
  int konce = 0, kliki = 0, serwa_startow = 0, serwa_stopow = 0;
  e.przekazniki.biegi_wolno = [&] { return wolno; };
  e.przekazniki.stan = [&](int n) { return p[n]; };
  e.przekazniki.ustaw = [&](int n, bool wl) {
    if (n <= 3) p[1] = p[2] = p[3] = false;
    p[n] = wl, ruszony[n] = true, kliki += wl;
    dwa |= p[1] + p[2] + p[3] > 1;
  };
  e.przekazniki.koniec = [&] { konce++; };
  e.serwa_test = [&] { return serwa; };
  e.serwa_start = [&] { serwa = true, serwa_startow++; };
  e.serwa_stop = [&] { serwa = false, serwa_stopow++; };
  uint32_t ms = 1000;
  auto czekaj = [&](uint32_t ile) { for (uint32_t k = ms + ile; ms < k; ms += 100) e.tick(ms, d); };
  auto klik = [&](uint32_t ile) { e.przycisk(true, ms), czekaj(ile), e.przycisk(false, ms); };
  auto czysc = [&] { for (bool &r : ruszony) r = false; kliki = konce = 0; };

  // strony
  bool widziane[STRON] = {};
  for (int i = 0; i < 2000; i++) czekaj(100), widziane[e.strona] = true;
  ok(widziane[S_REK] && widziane[S_TEMP] && widziane[S_SYSTEM], "strony same: rekuperacja, temperatury, sterownik");
  ok(!widziane[S_BMP] && !widziane[S_DHT] && !widziane[S_DS], "puste czujniki się nie pokazują same");
  ok(!widziane[S_WE] && !widziane[S_PRZEK] && !widziane[S_SERWA], "strony testów nie pokazują się same");
  e.strona = S_REK;
  for (int i = 0; i < STRON; i++) if (i != S_OT) { ok(e.strona == i, "kolejna strona"); klik(200); }
  ok(e.strona == S_REK, "po ostatniej pierwsza, bez OpenTherm nie ma jego strony");
  e.opentherm = true;
  klik(200), ok(e.strona == S_OT, "z OpenTherm jest druga");
  klik(200), ok(e.strona == S_TEMP, "potem temperatury");
  e.opentherm = false, e.strona = S_REK;
  while (e.strona != S_PRZEK) klik(200);
  czekaj(119000);
  ok(e.strona == S_PRZEK, "wybrana strona zostaje 2 minuty");
  czekaj(2000);
  ok(e.strona == S_REK, "po 2 minutach wraca");

  // test przekaźników bez zgody na biegi
  klik(2000);
  ok(e.strona == S_REK && kliki == 0, "długie na zwykłej stronie nic nie robi");
  while (e.strona != S_PRZEK) klik(200);
  klik(1200);
  ok(!e.przekazniki.trwa() && e.strona == S_SERWA, "1,2 s to jeszcze krótkie");
  while (e.strona != S_PRZEK) klik(200);
  p[4] = true, czysc();
  klik(1700);
  ok(e.przekazniki.trwa() && e.strona == S_PRZEK, "1,5 s uruchamia test, puszczenie nie przełącza strony");
  czekaj(6000);
  ok(!e.przekazniki.trwa() && kliki == 3 && konce == 1, "4 i 5 kliknęły (i powrót 4), test się skończył");
  ok(!ruszony[1] && !ruszony[2] && !ruszony[3] && !ruszony[6], "biegi i zasilanie nieruszone");
  ok(p[4] && !p[5], "4 i 5 wróciły do stanu sprzed testu");
  p[4] = false;

  // ze zgodą
  wolno = true, czysc();
  klik(1700), czekaj(10000);
  ok(kliki == 5 && ruszony[1] && ruszony[2] && ruszony[3] && !ruszony[6] && !dwa, "ze zgodą 1-5, nigdy dwa biegi naraz, bez 6");
  czysc(), klik(1700);
  while (!p[2]) czekaj(100);
  wolno = false, czekaj(100);
  ok(!p[1] && !p[2] && !p[3] && e.przekazniki.nr() == 4, "cofnięcie zgody od razu puszcza bieg");
  czekaj(6000);
  wolno = true, klik(1700);
  while (!p[3]) czekaj(100);
  e.przycisk(true, ms);
  ok(!e.przekazniki.trwa() && !p[1] && !p[2] && !p[3] && !p[4] && !p[5], "naciśnięcie przerywa i puszcza wszystko");
  czekaj(3000), e.przycisk(false, ms);
  ok(!e.przekazniki.trwa() && e.strona == S_PRZEK, "przytrzymanie po przerwaniu nie zaczyna od nowa");
  ms = 0xFFFFFF00u, czysc();
  e.przekazniki.start(ms);
  for (int i = 0; i < 100; i++, ms += 100) e.tick(ms, d);
  ok(!e.przekazniki.trwa() && kliki == 5, "przejście licznika czasu przez zero");

  // serwa
  while (e.strona != S_SERWA) klik(200);
  klik(1700);
  ok(!serwa, "bez PCA9685 test serw nie rusza");
  d.serwa = true, klik(1700);
  ok(serwa && serwa_startow == 1, "test serw ruszył");
  czekaj(130000);
  ok(e.strona == S_SERWA, "podczas testu strona się nie zmienia");
  klik(100);
  ok(!serwa && serwa_stopow == 1 && e.strona == S_SERWA, "naciśnięcie przerywa test serw");

  if (argc > 1) {
    Opis o{fopen(argv[1], "w")};
    d.godzina = "18:42", d.ip = "192.168.100.123", d.tryb = "Bieg 2", d.wersja = "0.2.4", d.przeplyw = 150, d.praca_min = 3727;
    const float pt[4] = {-3.4, 18.6, 22.1, 1.9}, h[4] = {81, 35, 44, 92};
    for (int i = 0; i < 4; i++) d.punkt[i] = d.dht_t[i] = pt[i], d.dht_h[i] = h[i];
    d.bmp_t = 23.9, d.bmp_p = 995.1, d.bmp_typ = "BMP180", d.ds[0] = -12.5, d.ds[1] = 21, d.we[1] = d.przek[1] = true;
    Ekrany w;
    w.przekazniki = e.przekazniki, wolno = false;
    auto strona = [&](int s) { w.strona = s, fprintf(o.f, "S\n"), w.rysuj(o, d); };
    for (int s = 0; s < STRON; s++) strona(s);
    d.ostrzezenie = "przekaźniki: brak odpowiedzi", strona(S_REK), d.serwo_nr = 16, d.serwo_krok = 1, strona(S_SERWA);
    w.przekazniki.start(0), w.przekazniki.tick(500), d.przek[1] = false, d.przek[3] = true, strona(S_PRZEK);
    d.ot_stan = "Cisza na linii: sprawdz przewody i adapter", strona(S_OT);
    d.ot_jest = true, d.ot_naw = 69, d.ot_wyw = 70, d.ot_pnaw = 36, d.ot_pwyw = 34, d.ot_kod = 0, strona(S_OT), d.ot_kod = 6, strona(S_OT);
    fclose(o.f);
  }
  printf(zle ? "BLEDOW: %d\n" : "wszystko dobrze\n", zle);
  return zle;
}
