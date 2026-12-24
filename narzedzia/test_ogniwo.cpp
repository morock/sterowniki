// Test nauki baterii (firmware/moduly/ogniwo.h) na symulowanym ogniwie:
//   g++ -std=c++17 -Wall -o test_ogniwo narzedzia/test_ogniwo.cpp && ./test_ogniwo
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../firmware/moduly/ogniwo.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
// ogniwo 2600 mAh, 0,18 oma, krzywa inna niż książkowa o kilka punktów
struct Swiat {
  Ogniwo o;
  std::vector<BatCykl> c;
  uint32_t t = 1800000000;
  double stan = 60;
  double poj = 2600, r = 0.18;
  float i = 0, v = 0, sr = NAN;
  int lad = 0;
  float lad_ma = 0;
  Swiat() {
    o.od_nowa(2000);
    podlacz();
  }
  void podlacz() {
    o.cykl = [this](const BatCykl &k) { c.push_back(k); };
    o.ladowarka = [this](float ma, float) { lad++, lad_ma = ma; };
  }
  double ocv() const {
    static const double S[12] = {0, 3, 10, 24, 46, 56, 63, 72, 80, 91, 98, 100};
    for (int k = 1; k < 12; k++)
      if (stan <= S[k]) return BAT_NAP[k - 1] + (stan - S[k - 1]) / (S[k] - S[k - 1]) * (BAT_NAP[k] - BAT_NAP[k - 1]);
    return 4.2;
  }
  void sek(bool ladowarka, float obc = 0) {
    if (ladowarka) {
      double a = std::min(1000.0, (4.2 - ocv()) / r * 1000);
      i = a < 60 ? 0 : -a;
    } else {
      i = obc > 0 ? obc : 130 + (t % 300 < 100 ? 90 : 0) + rand() % 40;
    }
    v = ocv() - i / 1000 * r + (rand() % 9 - 4) * 0.001;
    stan = std::min(100.0, std::max(0.0, stan - i / 3600 / poj * 100));
    if (!std::isnan(sr) && sr * i < 0 && fabsf(i - sr) > 100) sr = i;
    sr = std::isnan(sr) ? i : sr + (i - sr) / 60;
    const bool pelna = ladowarka && v > 4.15f && fabsf(sr) < 100;
    o.krok(t++, 1, v, 1, i, sr, stan, pelna);
  }
  void ladowanie(int s) { while (s--) sek(true); }
  void praca(int s, float obc = 0) { while (s--) sek(false, obc); }
  void do_konca() { while (ocv() > 3.32) sek(false); }
};
int main() {
  srand(7);
  Swiat s;
  s.ladowanie(4 * 3600);
  sprawdz(s.stan > 99 && s.c.size() == 1 && s.c[0].tryb == 1, "ladowanie zapisane jako jeden cykl");
  sprawdz(!s.o.poznana(), "czesciowe ladowanie nie udaje pomiaru pojemnosci");
  s.praca(3600);
  s.ladowanie(60);
  s.praca(120);
  s.ladowanie(100);
  s.praca(3600);
  sprawdz(s.c.size() == 1 && s.o.tryb() == 2, "krotkie podlaczenia ladowarki nie przerywaja cyklu");
  sprawdz(s.lad == 2 && s.lad_ma > 100, "test ladowarki po kazdym podlaczeniu");
  sprawdz(fabsf(s.o.opor() - 0.18f) < 0.03f, "opor ogniwa poznany ze skokow pradu");
  s.do_konca();
  s.ladowanie(5 * 3600);
  printf("   pojemnosc %.0f (prawda 2600), pomiarow %u, opor %.3f\n", s.o.z.poj, s.o.z.pomiarow, s.o.opor());
  sprawdz(s.c.size() == 3 && s.c[1].tryb == 2 && s.c[1].mah > 2000, "cala praca z baterii w jednym cyklu, z mAh");
  sprawdz(s.o.z.pomiarow == 2 && fabsf(s.o.z.poj - 2600) < 160, "pojemnosc po pierwszym pelnym cyklu do 6 %");
  for (int k = 0; k < 4; k++) s.praca(1200), s.do_konca(), s.ladowanie(5 * 3600);
  printf("   pojemnosc %.0f, pomiarow %u, krzywych %u, 3,7 V = %.0f%% (prawda 46)\n", s.o.z.poj, s.o.z.pomiarow, s.o.z.krzywych, s.o.stan(3.7f));
  sprawdz(fabsf(s.o.z.poj - 2600) < 80, "po pieciu cyklach do 3 %");
  sprawdz(s.o.z.krzywych >= 3 && fabsf(s.o.stan(3.7f) - 46) < 3, "krzywa napiecia poznana");
  // napięcie spoczynkowe przy dużym obciążeniu i ładowaniu
  s.praca(5000);
  s.praca(400, 700);
  sprawdz(fabsf(s.o.stan(s.o.spoczynkowe()) - s.stan) < 5, "procent dobry przy 700 mA");
  s.ladowanie(400);
  sprawdz(fabsf(s.o.stan(s.o.spoczynkowe()) - s.stan) < 5, "procent dobry w czasie ladowania");
  // restart w środku pracy
  s.praca(3600);
  const size_t ile = s.c.size();
  const float mah = s.o.trwa().mah;
  BatNauka zapis = s.o.z;
  s.o = Ogniwo();
  s.o.z = zapis;
  s.o.wczytany(2000);
  s.podlacz();
  s.t += 20;
  s.praca(5);
  s.o.po_starcie(s.t, 5, 0, 0);
  sprawdz(s.c.size() == ile && s.o.trwa().mah >= mah, "restart nie konczy cyklu");
  s.o.przed_snem();
  s.t += 7200;
  const float przed = s.o.trwa().mah;
  s.o.po_starcie(s.t, 5, 7195, 10);
  sprawdz(fabsf(s.o.trwa().mah - przed - 20) < 1 && s.c.size() == ile, "sen dolicza czas i mAh do cyklu");
  s.t += 7200;
  s.o.po_starcie(s.t, 5, 0, 0);
  sprawdz(s.c.size() == ile + 1 && s.o.z.kotwica == 0, "wylaczony na dlugo: cykl zamkniety, liczenie od nowa");
  zapis = {};
  s.o.z = zapis;
  s.o.wczytany(1500);
  sprawdz(s.o.z.poj == 1500 && !s.o.poznana() && s.o.stan(3.7f) == 40, "pusty zapis: wartosci na start");
  sprawdz(Ogniwo::do_pelnej(2000, 50, 1000) > 70 && Ogniwo::do_pelnej(2000, 50, 1000) < 90 && Ogniwo::do_pelnej(2000, 50, 0) == -1, "czas do pelnej");
  // test baterii
  TestBaterii b;
  b.start(1000);
  int k = 0;
  uint32_t ms = 1000;
  TestBaterii::Koniec e = TestBaterii::TRWA;
  while (e == TestBaterii::TRWA && k++ < 100) ms += 1000, e = b.tick(ms, ms - 1000, 200 - b.etap * 40);
  sprawdz(e == TestBaterii::GOTOWY && k == 55 && b.ma[0] == 200 && b.ma[4] == 40, "test baterii: 55 sekund, piec srednich");
  b.start(ms);
  for (k = 0; k < 9; k++) ms += 1000, e = b.tick(ms, k < 6 ? (k + 1) * 1000 : 200, 150);
  sprawdz(e == TestBaterii::TRWA && !b.trwa(), "dotkniecie przerywa test");
  b.start(ms);
  sprawdz(b.tick(ms + 1000, 1000, -300) == TestBaterii::LADOWARKA, "ladowarka przerywa test");
  puts("Wszystko dobrze");
}
