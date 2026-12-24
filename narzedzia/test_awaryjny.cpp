// Test programu awaryjnego (firmware/awaryjny): powód, plan powrotu, przyciski, napisy w granicach ekranu.
//   g++ -std=c++17 -I firmware/moduly -o test_awaryjny narzedzia/test_awaryjny.cpp && ./test_awaryjny [katalog na obrazki]
#include <cstdlib>
#include "../firmware/awaryjny/awaryjny.h"
#include "../firmware/awaryjny/plotno.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static uint16_t obraz[320 * 240];
static bool w_granicach = true;
struct Miara : Plotno {  // czy każdy napis mieści się na ekranie
  void napis(int x, int y, bool d, uint32_t c, const std::string &t, bool s) {
    const int w = szerokosc(t, d), a = s ? x - w / 2 : x;
    if (y0 == 0 && (a < 0 || a + w > 320 || y < 0 || y + (d ? 22 : 17) > 240)) w_granicach = false, printf("   za szeroki albo za nisko: \"%s\" x=%d..%d y=%d\n", t.c_str(), a, a + w, y);
    Plotno::napis(x, y, d, c, t, s);
  }
};
static void rysuj(Awaryjny &a, const char *kat, const char *nazwa) {
  Miara p;
  for (int y = 0; y < 240; y += Plotno::PAS) p.p = obraz + y * 320, p.y0 = y, a.rysuj(p);
  if (!kat) return;
  FILE *f = fopen((std::string(kat) + "/" + nazwa + ".ppm").c_str(), "wb");
  fprintf(f, "P6\n320 240\n255\n");
  for (uint16_t q : obraz) {
    q = q << 8 | q >> 8;
    const uint8_t c[3] = {(uint8_t) ((q >> 11) << 3), (uint8_t) ((q >> 5 & 63) << 2), (uint8_t) ((q & 31) << 3)};
    fwrite(c, 1, 3, f);
  }
  fclose(f);
}
int main(int, char **v) {
  AwNota n{};
  aw_nowy_start(n, 1, "0.50");
  sprawdz(n.ile == 1 && n.starty[0] == 1 && !n.zdrowy, "pierwszy start zapisany");
  aw_nowy_start(n, 4, "0.50");
  sprawdz(n.starty[0] == (4 | 0x80) && n.starty[1] == 1, "start po niecalej minucie oznaczony");
  sprawdz(aw_minuta(n) && !aw_minuta(n), "po minucie jeden zapis");
  for (int i = 0; i < 20; i++) aw_nowy_start(n, 3, "bardzo dluga nazwa wersji programu 0.50");
  sprawdz(n.ile == 8 && strlen(n.wersja) == 23, "lista startow i wersja przyciete");

  n = {};
  aw_nowy_start(n, 1, "0.50");
  sprawdz(aw_ustal(n, {false, true, true}) == AW_USZKODZONY && aw_powrot_za(AW_USZKODZONY, n, {}) == 0, "uszkodzony: czeka na wgranie");
  AwFakty prad = {true, true, true};
  sprawdz(aw_ustal(n, prad) == AW_PIERWSZY && aw_powrot_za(AW_PIERWSZY, n, prad) == 30, "brak pradu w pierwszej minucie: wraca po 30 s");
  n.proby = 1;
  sprawdz(aw_powrot_za(AW_PIERWSZY, n, prad) == 600, "druga proba po 10 min");
  n.proby = 3;
  sprawdz(aw_powrot_za(AW_PIERWSZY, n, prad) == 0 && aw_powrot_za(AW_PETLA, n, prad) == 0, "po trzech probach czeka na czlowieka");
  n.proby = 0;
  sprawdz(aw_ustal(n, {true, false, false}) == AW_PETLA, "petla restartow");
  n.powod = AW_NA_PROSBE;
  sprawdz(aw_ustal(n, {true, false, false}) == AW_NA_PROSBE && aw_ustal(n, {false, false, false}) == AW_USZKODZONY, "prosba, ale uszkodzony wazniejszy");

  sprawdz(aw_ustal(n, {true, false, false, true}) == AW_PODZIAL && aw_powrot_za(AW_PODZIAL, n, {true}) == 900 && aw_powrot_za(AW_PODZIAL, n, {}) == 0, "stary podzial: pierwsza instalacja");

  const char *kat = v[1];
  Awaryjny a;
  a.modul = "Mobilna1";
  a.siec = "DomowaSiecWiFi", a.siec_awaryjna = "Bociek", a.ip = "192.168.100.100", a.rssi = -61;
  a.prog_kb = 1690, a.miejsce_kb = 2560, a.nvs_uzyte = 1200, a.nvs_razem = 14000, a.ram_kb = 180;
  a.nota.powod = AW_NA_PROSBE;
  a.fakty = {true, false, false};
  snprintf(a.nota.wersja, sizeof(a.nota.wersja), "0.50");
  a.nota.magic = AwNota::MAGIC, a.nota.ile = 4;
  for (int i = 0; i < 4; i++) a.nota.starty[i] = 9 | 0x80;
  a.ustal();
  rysuj(a, kat, "prosba");
  sprawdz(a.trafiony(100, 170) == AA_START && a.trafiony(260, 170) == AA_STOP && a.trafiony(120, 220) == AA_NAPRAWA && a.trafiony(5, 5) == AA_NIC, "przyciski na stronie glownej");
  a.wstrzymaj();
  sprawdz(a.za() == 0 && !a.sekunda(), "wstrzymany nie wraca sam");
  a.nota.powod = 0;
  a.fakty = prad;
  a.ustal();
  int s = 0;
  while (!a.sekunda() && s < 100) s++;
  sprawdz(s == 29, "powrot dokladnie po 30 s");
  a.ustal();
  a.nie_spiesz();
  sprawdz(a.za() == 900, "dotkniecie daje 15 minut");
  a.ustal();
  rysuj(a, kat, "prad");
  a.fakty.brak_pradu = false, a.ustal(), rysuj(a, kat, "pierwszy");
  a.fakty.cofniety = false, a.ustal(), rysuj(a, kat, "petla");
  a.fakty.program_ok = false, a.ustal(), rysuj(a, kat, "uszkodzony");
  sprawdz(a.trafiony(100, 170) == AA_NIC, "uszkodzonego nie da sie uruchomic");
  a.fakty.program_ok = a.fakty.stary_podzial = true, a.ustal(), rysuj(a, kat, "podzial");
  a.fakty.na_miejscu = false, rysuj(a, kat, "podzial2"), a.fakty.na_miejscu = true;
  a.fakty.program_ok = a.fakty.stary_podzial = false, a.ustal();
  a.strona = AS_NAPRAWA, rysuj(a, kat, "naprawa");
  a.strona = AS_DIAG, rysuj(a, kat, "stan");
  a.strona = AS_SIEC, rysuj(a, kat, "siec_pusta");
  for (int i = 0; i < 288; i++) a.w_siec.dodaj(i > 150 && i < 170 ? AwWykres::BRAK : -62 - i % 17 - (i > 200 ? 12 : 0), i == 151);
  a.zaniki = 1, rysuj(a, kat, "siec");
  a.w_stary = a.w_siec, a.okres = 2, a.stary_do = "24.12, 22:50", rysuj(a, kat, "siec_stara"), a.okres = 0;
  a.strona = AS_BATERIA, rysuj(a, kat, "bateria_brak");
  a.bat.jest = true, a.bat.uklad = "INA3221", a.bat.v = 3.94f, a.bat.ma = 290, a.bat.poj = 2000, a.bat.kanaly = "Kanały: K1 3.94 V, K2 0.00 V, K3 5.02 V";
  sprawdz(a.bat.proc() >= 75 && a.bat.proc() <= 78 && !a.bat.slaba() && a.bat.prad() == "praca z baterii, 290 mA, ok. 5 h", "bateria: procent i czas");
  for (int i = 0; i < 288; i++) a.w_bat.dodaj(4100 - i * 2);
  rysuj(a, kat, "bateria");
  a.strona = AS_DIAG, rysuj(a, kat, "stan_bateria");
  a.bat.v = 3.3f, a.strona = AS_NAPRAWA, rysuj(a, kat, "naprawa_slaba");
  sprawdz(a.bat.slaba(), "slaba bateria: ostrzezenie");
  a.bat.ma = -500;
  sprawdz(!a.bat.slaba() && a.bat.prad() == "ładowanie, 500 mA", "przy ladowaniu bez ostrzezenia");
  a.strona = AS_LISTA, a.lista_tytul = "Sieci w okolicy";
  std::vector<AwFala> f = {{"Sasiad", 6, -50}, {"DomowaSiecWiFi", 6, -61}, {"Sasiad2", 5, -58}, {"", 7, -80}, {"Bardzo dluga nazwa sieci sasiada", 11, -85}, {"x", 1, -90}, {"y", 1, -91}};
  a.lista = aw_opis_sieci(f, a.siec), rysuj(a, kat, "sieci");
  sprawdz(a.lista.find("zatłoczony") != std::string::npos && a.lista.find("lepszy będzie 1.") != std::string::npos, "rada: wolniejszy kanal");
  sprawdz(aw_opis_sieci({{"DomowaSiecWiFi", 1, -61}, {"S", 11, -50}}, a.siec).find("w porządku") != std::string::npos && aw_opis_sieci({}, "").find("5 GHz") != std::string::npos, "kanal w porzadku, brak sieci");
  a.lista_tytul = "Test połączenia";
  a.lista = aw_opis_lacza("192.168.100.100", {10, 10, 1204}, {5, 0, 0}, -1, -61), rysuj(a, kat, "test_lacza");
  sprawdz(a.lista.find("nie działa internet") != std::string::npos, "test: siec bez internetu");
  sprawdz(aw_opis_lacza("r", {10, 6, 9}, {5, 5, 20}, 30, -80).find("zasięg jest słaby") != std::string::npos && aw_opis_lacza("r", {10, 10, 3}, {5, 5, 20}, 30, -50).find("Wszystko działa") != std::string::npos &&
          aw_opis_lacza("r", {10, 0, 0}, {5, 5, 20}, 30, -50).find("Wszystko działa") != std::string::npos, "test: wnioski");
  a.fakty.program_ok = false, a.kopia = true, a.ustal(), a.strona = AS_POWOD, rysuj(a, kat, "kopia");
  sprawdz(std::string(a.tytul()) == "Czeka na program główny", "po aktualizacji awaryjnego czeka na glowny");
  a.kopia = false;
  a.strona = AS_SIEC, a.ip = "", rysuj(a, kat, "siec_ap");
  a.strona = AS_NAPRAWA, rysuj(a, kat, "naprawa_ap");
  a.strona = AS_DIAG, rysuj(a, kat, "stan_ap");
  a.strona = AS_TESTY, rysuj(a, kat, "testy");
  a.strona = AS_DOTYK, a.dx = 150, a.dy = 120, rysuj(a, kat, "dotyk");
  a.strona = AS_KOLORY, rysuj(a, kat, "kolory");
  a.strona = AS_WGRYWANIE, a.procent = 42, rysuj(a, kat, "wgrywanie");
  a.blad_wgrywania = true, rysuj(a, kat, "blad");
  sprawdz(w_granicach, "napisy mieszcza sie na ekranie");
  puts("Wszystko dobrze");
}
