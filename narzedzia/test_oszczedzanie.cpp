// Test oszczędzania baterii (firmware/moduly/oszczedzanie.h), na komputerze:
//   g++ -std=c++17 -Wall -o test_oszczedzanie narzedzia/test_oszczedzanie.cpp && ./test_oszczedzanie
#include <cstdio>
#include <cstdlib>
#include "../firmware/moduly/oszczedzanie.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
// moduł w czasie: co sekundę tick, dotyk zeruje bezczynność
struct Modul {
  Oszczedzanie o;
  uint32_t ms, dotyk;
  bool bat = true, gasi = true, slaba = false, wolno = true;
  explicit Modul(int b = OB_WYKRYJ, uint32_t start = 5000) : ms(start), dotyk(start) {
    o.domyslne(b, 60);
    o.umie_spac = true;
  }
  int min(float m) {
    for (int i = 0; i < m * 60; i++) ms += 1000, o.tick(ms, ms - dotyk, bat, gasi, slaba, wolno);
    return o.stan();
  }
  void dotknij() {
    dotyk = ms;
    if (o.stan() >= 2) o.pokaz(ms);
  }
};
int main() {
  Modul a;
  sprawdz(a.min(19) == 0, "bateria: 19 min pelny ekran");
  sprawdz(a.min(2) == 1, "21 min przygaszony");
  sprawdz(a.min(18) == 1 && a.min(2) == 2, "41 min zgaszony");
  sprawdz(a.min(18) == 2 && a.min(2) == 3, "61 min sen");
  a.dotknij();
  sprawdz(a.min(19) == 0 && a.min(2) == 1, "dotyk liczy od nowa");
  a.dotknij();
  sprawdz(a.min(1) == 0, "dotyk przygaszonego rozjasnia");

  Modul s;
  s.bat = false;
  sprawdz(s.min(59) == 0 && s.min(2) == 1, "zasilacz: przygaszony po godzinie");
  sprawdz(s.min(58) == 1 && s.min(2) == 2, "zasilacz: zgaszony po 2 godzinach");
  sprawdz(s.min(600) == 2, "zasilacz: nigdy nie zasypia");
  s.bat = true;
  sprawdz(s.min(0.1f) == 2, "chwilowy odczyt baterii nic nie zmienia");
  sprawdz(s.min(1) == 0 && s.min(18) == 0, "odlaczony od pradu po 12 h nie zasypia od razu");
  sprawdz(s.min(42) == 3, "tylko po godzinie na baterii");

  Modul l;
  l.min(50);
  l.bat = false;
  sprawdz(l.min(1) == 0, "ladowarka przywraca zwykla prace");

  Modul o;
  o.min(45);
  o.o.pokaz(o.ms);
  sprawdz(o.min(4) == 0 && o.min(2) == 2, "ostrzezenie: 5 min pelnego ekranu, potem zgaszony");
  sprawdz(o.min(10) == 3, "i sen po godzinie od dotkniecia");

  Modul b;
  b.wolno = false;
  sprawdz(b.min(300) == 2, "budzik albo Webasto: zgaszony, ale nie spi");
  Modul u;
  u.o.umie_spac = false;
  sprawdz(u.min(300) == 2, "kociol i plytki bez snu: tylko zgaszony");
  Modul g;
  g.gasi = false;
  sprawdz(g.min(300) == 0, "Ekran gasnie sam = NIE: nic nie gasnie i nie zasypia");
  g.slaba = true;
  sprawdz(g.min(1) == 2, "slaba bateria gasi ekran mimo to");
  Modul n;
  n.o.u.b_sen = 0;
  sprawdz(n.min(300) == 2, "sen wylaczony w ustawieniach");
  Modul c;
  c.o.u.b_dim = 0, c.o.u.b_off = 0;
  sprawdz(c.min(59) == 0 && c.min(2) == 3, "sam sen, bez przygaszania");

  Modul k;
  k.o.zacznij_kontrole(k.ms);
  k.bat = false;  // miernik jeszcze nie ma sredniej
  k.min(0.2f);
  k.bat = true;
  sprawdz(k.min(1) == 2, "obudzil sie sam: ekran ciemny");
  sprawdz(k.min(0.5f) == 3, "po 90 s spi dalej");
  Modul k2;
  k2.o.zacznij_kontrole(k2.ms);
  k2.min(0.5f);
  k2.o.pokaz(k2.ms);
  sprawdz(k2.min(4) == 0, "obudzil sie sam i jest ostrzezenie: swieci");
  Modul z(OB_WYKRYJ, 0xFFFFFFFFu - 600000);
  sprawdz(z.min(19) == 0 && z.min(2) == 1 && z.min(41) == 3, "licznik milisekund przewija sie po 49 dniach");

  Oszczedzanie q;
  q.domyslne(OB_WYKRYJ, 60);
  sprawdz(!q.na_baterii(false, false) && q.na_baterii(true, true) && !q.na_baterii(true, false), "wykryj: decyduje miernik");
  q.domyslne(OB_JEST, 60);
  sprawdz(q.na_baterii(false, false) && !q.na_baterii(true, false), "jest: bez miernika zawsze bateria, z miernikiem widac ladowarke");
  q.u.bateria = OB_NIE_MA;
  sprawdz(!q.na_baterii(true, true), "nie ma: nigdy");
  q.domyslne(OB_WYKRYJ, 10);
  sprawdz(OSZ_MIN[q.u.s_off] == 10 && OSZ_MIN[q.u.b_off] == 40, "dawne 'Gasnie po 10 min' zostaje na zasilaczu");
  q.u.b_sen = 200, q.u.jasnosc = 0;
  q.popraw();
  sprawdz(q.u.b_sen == OSZ_CZASOW - 1 && q.u.jasnosc == 1, "zly zapis jest poprawiany");

  const uint32_t t = 1798100000;
  sprawdz(osz_pobudka(t, 0) == 0 && osz_pobudka(t, t - 5) == 0, "bez budzika");
  sprawdz(osz_pobudka(t, t + 8 * 3600) == t + 8 * 3600 - 696, "budzik za 8 h: 12 min wczesniej");
  sprawdz(osz_pobudka(t, t + 60) == t + 1, "budzik za chwile");
  sprawdz(osz_drzemka(t, 0, 0, true) == 600 && osz_drzemka(t, 0, 0, false) == 3600, "zagladanie co 10 min, bez miernika co godzine");
  sprawdz(osz_drzemka(t, t + 300, t + 1800, true) == 300 && osz_drzemka(t, t - 9, 0, true) == 5, "najblizsza pobudka");
  printf("Wszystko dobrze\n");
}
