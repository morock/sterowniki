// Test pełnego testu poboru (pobor.h).
//   g++ -std=c++17 -Wall -I narzedzia/zaslepki -I firmware/moduly -o test_pobor narzedzia/test_pobor.cpp && ./test_pobor
#include <cstdlib>
#include "../firmware/moduly/pobor.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static std::string czas(int m) { return std::to_string(m / 60) + " h"; }
int main() {
  {  // v0.86: miernik w innym module - brak własnego prądu nie przerywa, etapy trwają podany czas
    PelnyTest z;
    z.start(0, 60000);
    bool nic = true;
    for (uint32_t s = 1; s < 60; s++) nic &= z.tick(s * 1000, s * 1000 + 5000, NAN, true) == PelnyTest::TRWA && z.etap == 0;
    sprawdz(nic, "miernik obok: pierwszy etap trwa minute");
    uint32_t s = 60;
    for (; z.trwa() && z.etap < P_LEKKI && s < 2000; s++) z.tick(s * 1000, s * 1000 + 5000, NAN, true);
    sprawdz(z.etap == P_LEKKI && s >= 780 && s <= 800, "miernik obok: 13 etapow po minucie, potem sen");
    z.start(0, 60000);
    sprawdz(z.tick(10000, 100, NAN, true) == PelnyTest::DOTYK, "miernik obok: dotyk przerywa");
  }
  static const float MA[P_ILE] = {280, 200, 145, 130, 124, 210, 90, 60, 95, 85, 72, 75, 59, 14, 6.5f};
  PelnyTest t;
  uint32_t ms = 100000;
  t.start(ms);
  int s = 0;
  while (t.etap < P_LEKKI && s < 500) ms += 1000, s++, t.tick(ms, ms - 100000, MA[t.etap], true);
  sprawdz(s == 13 * 9, "trzynascie etapow po 9 s");
  t.wpisz(ms, MA[P_LEKKI]);
  sprawdz(t.etap == P_GLEBOKI && t.zostalo_s(ms) > 0 && t.zostalo_s(ms) <= 24, "zostal gleboki sen");
  sprawdz(t.opis(2000, czas).empty(), "przed koncem nie ma opisu");
  t.w.ma[P_GLEBOKI] = 6.5f, t.w.czas = 1, t.etap = -1;
  sprawdz(fabsf(t.czesc(P_EKRAN100, P_CIEMNY) - 150) < 0.1f && fabsf(t.czesc(P_LCD, P_BEZ_WIFI) - 64) < 0.1f, "udzial podswietlenia i Wi-Fi");
  const std::string o = t.opis(2000, czas);
  puts(o.c_str());
  sprawdz(o.find("gleboki sen: 6.5 mA, 307 h") != std::string::npos && o.find("nan") == std::string::npos, "opis");
  t.start(ms);
  for (s = 0; t.etap < P_LEKKI && s < 500; s++) ms += 1000, t.tick(ms, 1 << 30, 100, false);
  sprawdz(s == 11 * 9 && std::isnan(t.w.ma[P_KARTA]), "bez karty etap karty pominiety");
  t.w.czas = 1;
  sprawdz(t.opis(2000, czas).find("nan") == std::string::npos && t.opis(2000, czas).find("karta") == std::string::npos, "brak pomiaru nie trafia do opisu");
  t.start(ms);
  sprawdz(t.tick(ms + 5000, 100, 100, true) == PelnyTest::DOTYK && !t.trwa(), "dotkniecie przerywa");
  t.start(ms);
  t.tick(ms + 1000, 1000, NAN, true), t.tick(ms + 2000, 2000, 90, true), t.tick(ms + 3000, 3000, -300, true), t.tick(ms + 4000, 4000, -300, true);
  sprawdz(t.trwa() && t.tick(ms + 5000, 5000, -300, true) == PelnyTest::LADOWARKA, "ladowarka przerywa, jeden zly odczyt nie");
  puts("Wszystko dobrze");
}
