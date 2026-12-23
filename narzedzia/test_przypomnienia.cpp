// Test przypomnień, kosztu i trybu dla dzieci (firmware/moduly/przypomnienia.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_przyp narzedzia/test_przypomnienia.cpp && ./test_przyp
#include <cstdlib>
#include "../firmware/moduly/przypomnienia.h"
using namespace kolaj;
static int nr = 0;
static void ok(bool x, const char *co) {
  printf("%2d %s %s\n", ++nr, x ? "OK  " : "BLAD", co);
  if (!x) exit(1);
}
int main() {
  const int32_t sr = 20810;  // środa 23.12.2026
  std::string t;
  bool p;
  int k;
  ok(Przypomnienia::tydzien_dnia(sr) == 2, "20810 to sroda");
  Przypomnienia a;
  ok(!a.sprawdz(0, 18, t, p, k) && !a.sprawdz(sr, 18, t, p, k), "wylaczone: nic nie pokazuje");
  a.ustaw_dzien(5);
  ok(a.odbior(sr) == sr + 2, "piatek za 2 dni");
  ok(!a.sprawdz(sr, 18, t, p, k), "w srode jeszcze nie");
  ok(!a.sprawdz(sr + 1, 17, t, p, k), "w czwartek o 17 jeszcze nie");
  ok(a.sprawdz(sr + 1, 18, t, p, k) && !p && k == -1, "w czwartek o 18 tak");
  a.wyslane(k);
  ok(!a.sprawdz(sr + 1, 19, t, p, k), "drugi raz tego dnia nie");
  ok(!a.sprawdz(sr + 8, 21, t, p, k) && a.sprawdz(sr + 8, 20, t, p, k), "za tydzien, tylko przez 3 godziny");
  a.sprawdz(sr, 1, t, p, k);
  a.ustaw_co(2);
  ok(a.odbior(sr) == sr + 2 && a.odbior(sr + 3) == sr + 16, "co 2 tygodnie");
  a.przesun(1);
  ok(a.odbior(sr) == sr + 9 && a.przesuniecie() == 1, "przesuniete o tydzien");
  a.sprawdz(sr + 9, 1, t, p, k);
  ok(a.odbior(sr + 9) == sr + 9 && a.przesuniecie() == 0, "w dniu odbioru");
  for (int c = 1; c <= 4; c++)
    for (int d = 1; d <= 7; d++)
      for (int n = 0; n < c; n++) {
        Przypomnienia b;
        b.dzis = sr + d * 3;
        b.ustaw_dzien(d), b.ustaw_co(c), b.przesun(n);
        const int32_t x = b.odbior(b.dzis);
        if (!x || Przypomnienia::tydzien_dnia(x) != d - 1 || (x - b.dzis) / 7 != n || b.odbior(x + 1) != x + 7 * c) ok(false, "wszystkie dni i odstepy");
      }
  ok(true, "wszystkie dni i odstepy");

  Przypomnienia f;
  f.ustaw(PR_FILTRY, 6);  // zanim znana jest data
  ok(!f.sprawdz(sr, 18, t, p, k) && f.u.zrobione[0] == sr && f.opis(0) == "za 90 dni", "filtry co 3 miesiace, liczone od dzis");
  ok(f.sprawdz(sr + 90, 18, t, p, k) && p && k == PR_FILTRY, "pytanie po 90 dniach");
  f.wyslane(k);
  f.odpowiedz(t, false);
  ok(!f.sprawdz(sr + 90, 19, t, p, k) && f.sprawdz(sr + 91, 18, t, p, k) && f.opis(0) == "po terminie", "Nie: pyta znowu jutro");
  f.odpowiedz(t, true);
  ok(!f.sprawdz(sr + 91, 18, t, p, k) && f.opis(0) == "za 90 dni", "Tak: liczy od nowa");

  PogodaDni d{};
  for (int i = 0; i < 14; i++) d.dodaj(sr - 14 + i, i < 7 ? 5 : -5);  // drugi tydzień zimniejszy
  const float s7 = stopniodni(d, sr - 7, 7), s14 = stopniodni(d, sr - 14, 7);
  ok(s7 == 175 && s14 == 105, "stopniodni");
  ok(std::isnan(stopniodni(d, sr - 6, 7)), "brak dzisiejszej pogody");
  ok(koszt_tygodnia(70, 56, 1.5f, s7, s14) ==
         "Ostatnie 7 dni: 70 kg = 105 zl\nw porownaniu z poprzednim tygodniem: 25% wiecej\nprzy takiej samej pogodzie: 25% mniej", "koszt tygodnia");
  ok(koszt_tygodnia(70, NAN, NAN, NAN, NAN) == "Ostatnie 7 dni: 70 kg", "bez ceny i poprzedniego tygodnia");
  ok(koszt_tygodnia(NAN, 5, 1, 1, 1).empty(), "za malo danych");

  ok(ubranie(-4, -1, 73, 80) == "Zaloz czapke, szalik i rekawiczki. Bedzie snieg!", "mroz i snieg");
  ok(ubranie(5, 9, 3, 10) == "Zaloz czapke i ciepla kurtke", "chlodno");
  ok(ubranie(12, 16, 61, 90) == "Zaloz kurtke. Wez parasol", "deszcz");
  ok(ubranie(24, 28, 0, 0) == "Cieplo, wystarczy koszulka" && ubranie(NAN, 1, 0, 0).empty(), "lato i brak pogody");
  puts("Wszystko OK");
}
