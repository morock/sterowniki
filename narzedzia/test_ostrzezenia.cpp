// Test logiki potwierdzania ostrzeżeń (firmware/moduly/ostrzezenia.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_ostrzezenia narzedzia/test_ostrzezenia.cpp && ./test_ostrzezenia
#include <cstdio>
#include <cstdlib>
#include "../firmware/moduly/ostrzezenia.h"
using namespace kolaj;

static uint32_t ms = 1000;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
// jeden krok: kocioł (jeśli ostrzega) i podgląd, który widzi jego ogłoszenie
static void kociol(Ostrzezenia &k, const char *opis) {
  k.poczatek(ms);
  if (opis) k.dodaj("kociol", "Kociol", opis, 1);
  k.koniec();
}
static uint8_t flagi(Ostrzezenia &k, const char *opis) { return k.widziane("kociol", opis) ? 1 | OST_WIDZIANE : 1; }
static void podglad(Ostrzezenia &p, const char *opis, uint8_t f) {
  p.poczatek(ms);
  if (opis) p.dodaj("kociol", "Kociol", opis, 2, f);
  p.koniec();
}
static int wyslij(Ostrzezenia &z, Ostrzezenia *k, Ostrzezenia *b) {
  int n = 0;
  z.do_wyslania([&](const std::string &kto, uint8_t r) {
    n++;
    if (k) k->przyjmij(kto, r);
    if (b) b->przyjmij(kto, r);
  });
  return n;
}

int main() {
  const char *W1 = "Malo wegla: 12.3 kg", *W2 = "Malo wegla: 9.87 kg", *Z = "PIEC CHYBA ZGASL, woda 38.2°";
  const char *INNE[] = {W1, Z, "Podajnik nie rusza, woda 45.0°", "ryzyko oblodzenia, wyrzut -1.2°", "ekspander przekaznikow nie odpowiada"};
  bool rozne = true;
  for (auto a : INNE) for (auto b : INNE) if (a != b && ost_rodzaj(a) == ost_rodzaj(b)) rozne = false;
  sprawdz(rozne, "rozne ostrzezenia maja rozne rodzaje");
  sprawdz(ost_rodzaj(W1) == ost_rodzaj(W2) && ost_rodzaj(Z) == ost_rodzaj("PIEC CHYBA ZGASL, woda --"), "zmiana liczb nie zmienia rodzaju");

  Ostrzezenia k, a, b, c;
  kociol(k, W1); podglad(a, W1, 1); podglad(b, W1, 1);
  sprawdz(k.maska && a.maska && b.maska && !a.tekst.empty(), "przed kliknieciem ostrzegaja wszystkie");
  a.kliknieto();
  sprawdz(!a.maska && a.tekst.empty(), "klikniety modul cichnie od razu");
  sprawdz(wyslij(a, nullptr, nullptr) == 1, "wysyla potwierdzenie (tu: zgubione)");
  ms += 1000; kociol(k, W2); podglad(a, W2, flagi(k, W2)); podglad(b, W2, flagi(k, W2));
  sprawdz(k.maska && b.maska && !a.maska, "zgubiony pakiet: reszta jeszcze ostrzega");
  sprawdz(wyslij(a, &k, nullptr) == 0, "nie powtarza czesciej niz co 3 s");
  ms += 2000; kociol(k, W2); podglad(a, W2, flagi(k, W2));
  sprawdz(wyslij(a, &k, nullptr) == 1, "powtarza po 3 s, odbiera tylko kociol");
  ms += 1000; kociol(k, W2); podglad(b, W2, flagi(k, W2)); podglad(c, W2, flagi(k, W2)); podglad(a, W2, flagi(k, W2));
  sprawdz(!k.maska && !b.maska, "kociol i drugi podglad ucichly przez rozgloszenie");
  sprawdz(!c.maska && c.tekst.empty(), "modul wlaczony pozniej tez milczy");
  ms += 5000; podglad(a, W2, flagi(k, W2));
  sprawdz(wyslij(a, nullptr, nullptr) == 0, "przyjete potwierdzenie nie jest juz powtarzane");

  ms += 1000; kociol(k, Z); podglad(a, Z, flagi(k, Z)); podglad(b, Z, flagi(k, Z));
  sprawdz(k.maska && a.maska && b.maska, "po potwierdzeniu wegla zgasniecie pieca ostrzega wszedzie");

  ms += 60000; kociol(k, nullptr); podglad(b, nullptr, 0);
  ms += 1000; kociol(k, W1); podglad(b, W1, 1);
  sprawdz(!k.maska && !b.maska, "krotka przerwa nie kasuje potwierdzenia");
  ms += OST_PAMIEC_MS + 1; kociol(k, nullptr); podglad(b, nullptr, 0);
  ms += 1000; kociol(k, W1); podglad(b, W1, 1);
  sprawdz(k.maska && b.maska, "po dluzszej przerwie ostrzega od nowa");
  b.przyjmij("kociol", 0);
  podglad(b, W1, 1);
  sprawdz(!b.maska, "potwierdzenie ze starszej wersji (bez rodzaju) dziala");
  b.przyjmij("kociol", ost_rodzaj(Z));
  podglad(b, Z, 1);
  sprawdz(b.maska, "spoznione potwierdzenie innego ostrzezenia jest pomijane");

  Ostrzezenia s;  // stary kociol nigdy nie rozglasza OST_WIDZIANE
  podglad(s, W1, 1); s.kliknieto();
  int n = 0;
  for (int i = 0; i < 120; i++) { n += wyslij(s, nullptr, nullptr); ms += 1000; podglad(s, W1, 1); }
  sprawdz(n == OST_POWTOREK && !s.maska, "stara wersja kotla: 10 powtorek i cisza");
  puts("Wszystko OK");
}
