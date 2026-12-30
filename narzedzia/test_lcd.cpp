// Test wyświetlacza znakowego (firmware/moduly/lcd_znaki.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_lcd narzedzia/test_lcd.cpp && ./test_lcd
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../firmware/moduly/lcd_znaki.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
// udawany HD44780 za PCF8574: dane bierze na opadającym E, zaczyna w trybie 8-bitowym
struct Szyna {
  bool jest = true, osiem = true, polowa = false, bl = false;
  uint8_t stare = 0, wyzsza = 0, adr = 0;
  char ram[128];
  int bajtow = 0;
  Szyna() { for (char &c : ram) c = '#'; }
  void czekaj(int) {}
  void rozkaz(uint8_t v, bool rs) {
    if (rs) ram[adr++ & 127] = v;
    else if (v & 0x80) adr = v & 127;
    else if ((v & 0xF0) == 0x30) osiem = true, polowa = false;
    else if ((v & 0xF0) == 0x20) osiem = false;
    else if (v == 1) { for (char &c : ram) c = ' '; adr = 0; }
  }
  bool ciag(uint8_t a, const uint8_t *b, int n) {
    if (!jest || a != 0x27) return false;
    for (int i = 0; i < n; i++, bajtow++) {
      const uint8_t v = b[i];
      if (stare & 4 && !(v & 4) && stare & 2) { if (!osiem) polowa = !polowa; }
      else if (stare & 4 && !(v & 4)) {
        if (osiem) rozkaz(stare & 0xF0, stare & 1);
        else if (!polowa) wyzsza = stare & 0xF0, polowa = true;
        else polowa = false, rozkaz(wyzsza | stare >> 4, stare & 1);
      }
      stare = v, bl = v & 8;
    }
    return true;
  }
  bool lcd = true;  // false = sam ekspander
  bool odbierz(uint8_t a, uint8_t *b, int) {
    if (!jest || a != 0x27) return false;
    *b = lcd && (stare & 6) == 6 ? stare & (osiem || !polowa ? 0x0F : 0xFF) : stare;
    return true;
  }
  std::string linia(int od, int n) const { return std::string(ram + od, n); }
};
int main() {
  sprawdz(lcd_tekst("Zażółć 21,6°", 14) == "Zazolc 21,6\xDF  ", "ogonki i stopien");
  sprawdz(lcd_tekst("123456789012345678901234", 20).size() == 20 && lcd_tekst("\xE2\x82\xAC!", 4) == "?!  ", "obciecie i nieznany znak");
  sprawdz(pcf_adres(0x20) && pcf_adres(0x27) && pcf_adres(0x3F) && !pcf_adres(0x28) && !pcf_adres(0x40) && !pcf_adres(0x76), "adresy PCF8574");
  Szyna s;
  LcdZnaki<Szyna> l;
  sprawdz(l.start(s, 0x27) && !s.osiem && s.linia(0, 20) == std::string(20, ' '), "start: 4 bity, czysty ekran");
  const char *T[4] = {"14:25:07  30.12", "Dom      21.6\xC2\xB0 46%", "trzecia", "czwarta linia ekranu"};
  const int GDZIE[4] = {0x00, 0x40, 0x14, 0x54};
  bool ok = true;
  for (int i = 0; i < 4; i++) ok &= l.linia(s, i, lcd_tekst(T[i], 20)) == 1;
  for (int i = 0; i < 4; i++) ok &= s.linia(GDZIE[i], 20) == lcd_tekst(T[i], 20);
  sprawdz(ok, "4 linie na swoich miejscach");
  const int ile = s.bajtow;
  sprawdz(l.linia(s, 1, lcd_tekst(T[1], 20)) == 0 && s.bajtow == ile, "bez zmian nic nie wysyla");
  sprawdz(s.bl, "podswietlenie zapalone");
  l.swiatlo = false;
  sprawdz(l.podswietl(s) && !s.bl && l.linia(s, 0, lcd_tekst("a", 20)) == 1 && !s.bl, "podswietlenie zgaszone zostaje zgaszone");
  // przerwane w połowie znaku: start od nowa musi się odnaleźć
  const uint8_t pol[2] = {0x44, 0x40};
  s.ciag(0x27, pol, 2);
  sprawdz(l.start(s, 0x27) && l.linia(s, 2, lcd_tekst("po przerwie", 20)) == 1 && s.linia(0x14, 11) == "po przerwie", "start po przerwanym znaku");
  s.jest = false;
  sprawdz(l.linia(s, 0, lcd_tekst("b", 20)) == -1 && !l.start(s, 0x27), "odlaczony = blad");
  s.jest = true;
  l.kol = 16, l.wier = 2;
  sprawdz(l.start(s, 0x27) && l.linia(s, 1, lcd_tekst("dol", 16)) == 1 && s.linia(0x40, 3) == "dol" && l.linia(s, 2, lcd_tekst("x", 16)) == 0, "16x2");
  sprawdz(lcd_poznaj(s, 0x27) == 1 && l.linia(s, 0, lcd_tekst("po pytaniu", 16)) == 1 && s.linia(0, 10) == "po pytaniu", "poznaje LCD w trybie 4 bitow i nic nie psuje");
  Szyna n;
  sprawdz(lcd_poznaj(n, 0x27) == 1, "poznaje LCD zaraz po wlaczeniu");
  Szyna p;
  p.lcd = false, p.stare = 0xFF;
  sprawdz(lcd_poznaj(p, 0x27) == 0 && p.stare == 0xFF, "sam ekspander to nie LCD, wyjscia wracaja");
  p.stare = 0x0F;
  sprawdz(lcd_poznaj(p, 0x27) == 0 && p.stare == 0x0F, "wyjscia wracaja takze z innego stanu");
  p.jest = false;
  sprawdz(lcd_poznaj(p, 0x27) == -1 && lcd_poznaj(p, 0x76) == -1, "brak odpowiedzi i obcy adres");
  puts("wszystko dobrze");
}
