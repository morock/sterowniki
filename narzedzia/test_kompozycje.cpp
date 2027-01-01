// Test układu kompozycji (kompozycje_dane.h).
//   g++ -std=c++17 -Wall -I firmware/moduly -o /tmp/t narzedzia/test_kompozycje.cpp && /tmp/t
#define KAFELKI_SAMA_LOGIKA
#include "../firmware/moduly/kompozycje_dane.h"
#include <random>
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
int main() {
  uint8_t p[12];
  uint16_t w;
  KompEkran e;
  sprawdz(e.uloz(p, &w) && w == 0xFFF && e.napraw(), "pusty ekran: 12 wolnych pol");
  e.dodaj(KF_DWOR, KR_22), e.dodaj(KF_DZIS, KR_21), e.dodaj(KF_JUTRO, KR_21), e.dodaj(KK_POJUTRZE, KR_21), e.dodaj(KF_CIS, KR_21);
  sprawdz(e.ile == 5 && e.uloz(p, &w) && p[0] == 0 && p[1] == 2 && p[2] == 6 && p[3] == 8 && p[4] == 10 && !w, "pogoda uklada sie jak w 0.99");
  sprawdz(!e.dodaj(KK_OPADY, KR_11) && !e.dodaj_gdzie_wejdzie(KK_OPADY) && e.ile == 5, "pelny ekran nie przyjmie wiecej");
  sprawdz(e.usun(3) && e.ile == 4 && e.k[3].typ == KF_CIS && e.uloz(p, &w) && p[3] == 8 && w == 0xC00, "po usunieciu reszta sie dosuwa");
  sprawdz(!e.usun(9) && !e.usun(-1) && !e.rozmiar(-1) && !e.zamien(0, 0), "zly numer nic nie zmienia");
  sprawdz(e.zamien(0, 3) && e.k[0].typ == KF_CIS && e.k[3].typ == KF_DWOR, "zamiana");
  KompEkran c;
  for (int i = 0; i < 12; i++) c.dodaj(KK_MODUL, KR_11, 100 + i, "Nazwa bardzo dluga");
  sprawdz(c.ile == 12 && !c.rozmiar(0) && c.k[0].roz == KR_11 && strlen(c.k[0].nazwa) == 11, "12 malych: nie ma jak powiekszyc");
  c.usun(11), c.usun(10), c.usun(9), c.usun(8);
  sprawdz(c.rozmiar(0) && c.k[0].roz == KR_21 && c.rozmiar(0) && c.k[0].roz == KR_22 && c.rozmiar(0) && c.k[0].roz == KR_41 && c.rozmiar(0) && c.k[0].roz == KR_11, "rozmiary po kolei, w kolko");
  sprawdz(c.ma(KK_MODUL, 103) && !c.ma(KK_MODUL, 999), "ma");
  KompEkran d;
  sprawdz(!d.dodaj(KK_WYKRES, KR_21) && d.dodaj_gdzie_wejdzie(KK_WYKRES) && d.k[0].roz == KR_41 && d.rozmiar(0) && d.k[0].roz == KR_42, "wykres tylko na cala szerokosc");
  KompEkran z = e;
  z.k[1].roz = 9;
  sprawdz(!z.napraw() && !z.ile, "uszkodzony rozmiar: pusty ekran");
  z = e, z.k[0].typ = 20;
  sprawdz(!z.napraw(), "nieznany kafelek");
  z = e, z.ile = 200;
  sprawdz(!z.napraw() && z.wersja == 1, "zla liczba kafelkow");
  // losowe zmiany: układ zawsze poprawny, kafelki się nie nakładają
  std::mt19937 r(7);
  KompEkran x;
  bool dobrze = true;
  for (int n = 0; n < 200000 && dobrze; n++) {
    const int a = r() % 13, b = r() % 13;
    switch (r() % 4) {
      case 0: x.dodaj(r() % 2 ? r() % KF_ILE : KK_WODA + r() % (KK_ILE - KK_WODA), r() % KR_ILE); break;
      case 1: if (r() % 3 == 0) x.usun(a); break;
      case 2: x.zamien(a, b); break;
      default: x.rozmiar(a);
    }
    uint16_t m = 0;
    dobrze = x.uloz(p, &w);
    for (int i = 0; i < x.ile && dobrze; i++) {
      const uint16_t t = KompEkran::maska(p[i], KR_SZER[x.k[i].roz], KR_WYS[x.k[i].roz]);
      dobrze = !(m & t) && !(t & ~0xFFF), m |= t;
    }
    dobrze = dobrze && (m | w) == 0xFFF && !(m & w);
    KompEkran y = x;
    dobrze = dobrze && y.napraw() && y.te_same(x);
  }
  sprawdz(dobrze, "200 000 losowych zmian");
  puts("Wszystko OK");
}
