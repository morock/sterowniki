// g++ -std=c++17 -Wall -o /tmp/t narzedzia/test_siec.cpp && /tmp/t
#define SIEC_TEST
#include "../firmware/czujniki/siec.h"
#include <cstdio>
using namespace siec;
static int zle = 0, ile_t = 0;
#define SPR(w) do { ile_t++; if (!(w)) zle++, printf("ZLE %d: %s\n", __LINE__, #w); } while (0)

struct Test : Logika {
  std::vector<std::pair<int, std::string>> wyszlo;
  void wszystkim_(Typ t, const void *d, size_t n) override { wyszlo.push_back({t, std::string((const char *) d, n)}); }
  void oglos() { ogloszenie_(); }
};
static std::string pakiet(const char *kto, uint8_t typ, const void *d, size_t n, uint8_t wersja = 3) {
  Naglowek h{};
  h.magic = MAGIC, h.wersja = wersja, h.typ = typ, h.dlugosc = n;
  strncpy(h.nazwa, kto, 23);
  return std::string((char *) &h, sizeof(h)) + std::string((const char *) d, n);
}
static bool daj(Test &t, const std::string &p, uint32_t ms) { return t.przyjmij((const uint8_t *) p.data(), p.size(), ms); }
static std::string obecny(const char *kto, uint8_t alarm, const char *opis) {
  Obecny o{};
  o.alarm = alarm;
  strncpy(o.opis, opis, 41);
  return pakiet(kto, S_OBECNY, &o, sizeof(o));
}

int main() {
  const float N = NAN, T[6] = {N, 20.04f, 5.5f, N, N, N}, H[6] = {N, 45, N, N, N, N};
  Test t;
  t.nazwa = "bociek-1";
  t.wysw = "Łazienka górna ąęźć długa nazwa";
  const int32_t G = dni_od_1970(2026, 12, 23) * 24 + 3;
  SPR(dni_od_1970(1970, 1, 1) == 0 && dni_od_1970(2000, 3, 1) == 11017);
  t.tick(T, H, G, 1000);
  t.oglos();
  SPR(t.wyszlo.size() == 3 && t.wyszlo[0].first == 21 && t.wyszlo[1].first == 26 && t.wyszlo[2].first == 29);
  SPR(std::string(((Obecny *) t.wyszlo[0].second.data())->opis) == "20.0°  5.5°");
  SPR(std::string(((Nazwa *) t.wyszlo[1].second.data())->nazwa) == "Lazienka gorna aezc");
  SPR(((Ekran *) t.wyszlo[2].second.data())->czujnikow == 2);
  // czujniki: bez pustych miejsc, historia
  const float T2[6] = {N, 22.0f, 4, N, N, N};
  t.tick(T2, H, G + 2, 2000);
  Czujniki c;
  t.czujniki(c);
  SPR(std::string(c.c[0].n) == "DHT 2" && c.c[0].t == 220 && c.c[0].h == 450 && c.c[0].tmin == 200 && c.c[0].tmax == 220);
  SPR(std::string(c.c[1].n) == "DS 1" && c.c[1].h == BRAK && c.c[2].t == BRAK && c.glowny == 0);
  SPR(c.ost == G + 2 && c.hist[23] == 220 && c.hist[22] == BRAK && c.hist[21] == 200 && c.hist[20] == BRAK);
  t.tick(T2, H, G + 100, 3000);
  t.czujniki(c);
  SPR(c.hist[23] == 220 && c.hist[21] == BRAK && c.c[0].tmin == 220);  // przerwa i nowy dzień
  uint8_t z = 0;
  SPR(daj(t, pakiet("pog", S_CHCE_CZ, &z, 1), 3000));
  SPR(!daj(t, pakiet("bociek-1", S_CHCE_CZ, &z, 1), 3000));  // własny
  SPR(!daj(t, pakiet("pog", S_CHCE_CZ, &z, 1, 2), 3000));    // inna wersja
  SPR(!daj(t, "smiec", 3000));
  // ostrzeżenie i "Rozumiem"
  t.wyszlo.clear();
  daj(t, obecny("kociol", 1, "Malo wegla 12 kg"), 4000);
  Nazwa n{};
  strcpy(n.nazwa, "Kociol");
  daj(t, pakiet("kociol", S_NAZWA, &n, sizeof(n)), 4000);
  t.tick(T, H, G, 4000);
  SPR(t.alarm() && t.ostrz.tekst == "Kociol: Malo wegla 12 kg" && t.wyszlo.empty());
  t.rozumiem();
  SPR(!t.alarm() && t.wyszlo.size() == 1 && t.wyszlo[0].first == 30);
  SPR(t.wyszlo[0].second.size() == 24 && !strcmp(t.wyszlo[0].second.data(), "kociol") &&
      (uint8_t) t.wyszlo[0].second[23] == kolaj::ost_rodzaj("Malo wegla 11 kg"));
  t.tick(T, H, G, 8000);
  SPR(t.wyszlo.size() == 2);  // powtarza, dopóki kocioł nie przyjmie
  daj(t, obecny("kociol", 1 | kolaj::OST_WIDZIANE, "Malo wegla 11 kg"), 9000);
  t.tick(T, H, G, 9000);
  t.tick(T, H, G, 13000);
  SPR(t.wyszlo.size() == 2 && !t.alarm());
  daj(t, obecny("kociol", 1, "PIEC CHYBA ZGASL"), 14000);
  t.tick(T, H, G, 14000);
  SPR(t.alarm());
  char k[24] = "kociol";
  k[23] = (char) kolaj::ost_rodzaj("PIEC CHYBA ZGASL");
  daj(t, pakiet("pog", S_ROZUMIEM, k, 24), 14500);  // kliknięto gdzie indziej
  t.tick(T, H, G, 15000);
  SPR(!t.alarm() && t.wyszlo.size() == 2);
  t.tick(T, H, G, 40000);
  SPR(t.moduly.empty());
  // pełna lista: spokojny moduł się nie mieści, ostrzegający tak
  for (int i = 0; i < 30; i++) daj(t, obecny(("m" + std::to_string(i)).c_str(), 0, "ok"), 50000);
  SPR(t.moduly.size() == Logika::MODULOW);
  daj(t, obecny("kociol", 1, "Malo wegla"), 50000);
  t.tick(T, H, G, 50000);
  SPR(t.moduly.size() == Logika::MODULOW && t.ostrz.tekst == "kociol: Malo wegla");
  // łamanie tekstu
  auto l = zawin("Kocioł: mało węgla 12 kg", 13);
  SPR(l.size() == 2 && l[0] == "Kocioł: mało" && l[1] == "węgla 12 kg");
  l = zawin("abcdefghijklmnop\nx", 5);
  SPR(l.size() == 5 && l[0] == "abcde" && l[3] == "p" && l[4] == "x");
  l = zawin("abcde fg", 5);
  SPR(l.size() == 2 && l[0] == "abcde" && l[1] == "fg");
  SPR(zawin("", 5).empty());
  printf("%d/%d OK\n", ile_t - zle, ile_t);
  return zle != 0;
}
