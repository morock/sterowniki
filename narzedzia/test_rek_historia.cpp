// Test wykresów rekuperatora (firmware/czujniki/rek_siec.h): ciśnienie i historia po restarcie, na komputerze:
//   g++ -std=c++17 -I narzedzia/zaslepki -o t narzedzia/test_rek_historia.cpp && ./t
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <string>
#define private public
#include "../firmware/czujniki/rek_siec.h"
#undef private
using namespace rek_siec;
uint32_t esphome::zegar = 1000;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
static std::unique_ptr<Rekuperator> r;
static float t[ZRODEL], h[ZRODEL];
static float cis = NAN;
static time_t czas = 1798000000 / 3600 * 3600;
static void start() { r.reset(new Rekuperator()); r->init(0); }
static void sek(int n) {
  while (n--) { esphome::zegar += 1000; czas++; r->bmp_p = cis; r->tick(t, h, czas, true); }
}
static AkwHist wykres(int p) { AkwHist x{}; r->historia_wykresu_(p, x); return x; }
static int godzin(int p) { int n = 0; AkwHist x = wykres(p); for (auto v : x.t) n += v != AKW_BRAK; return n; }

int main() {
  setenv("TZ", "UTC", 1);
  for (int i = 0; i < ZRODEL; i++) t[i] = h[i] = NAN;
  t[5] = -3.5f; t[6] = 18; t[1] = 21; t[7] = 8;  // DS1 czerpnia, DS2 nawiew, DHT1 wyciag, DS3 wyrzut
  start();
  sek(60);
  sprawdz(godzin(REK_PUNKTOW) == 0, "bez BMP wykres cisnienia jest pusty");
  cis = 0; sek(60);
  sprawdz(godzin(REK_PUNKTOW) == 0, "bledny odczyt 0 hPa nie wchodzi na wykres");
  cis = 1013.2f; sek(3600 * 5);
  sprawdz(wykres(4).t[AKW_GODZ - 2] == 10132 && wykres(4).czujnik == 4, "cisnienie: hPa x10, punkt 4");
  sprawdz(wykres(0).t[AKW_GODZ - 2] == -350, "temperatura: x100 jak dotad");
  const int przed = godzin(0);
  sprawdz(przed == 6 && godzin(4) == 6, "6 godzin na wykresie");
  start();  // zanik pradu w tej samej godzinie, bez zapisu przy wylaczaniu
  sek(20);
  sprawdz(godzin(0) == przed && godzin(4) == przed, "po zaniku pradu godziny zostaly, takze cisnienie");
  sprawdz(r->d.p[0].tmin == -3.5f, "min / max dzis tez zostaje");
  sek(1200);
  r->zapisz_historie();  // zwykly restart / aktualizacja
  start();
  czas += 3 * 3600;      // 3 godziny bez pradu
  sek(20);
  { AkwHist x = wykres(0);
    sprawdz(x.t[AKW_GODZ - 1] != AKW_BRAK && x.t[AKW_GODZ - 2] == AKW_BRAK && x.t[AKW_GODZ - 3] == AKW_BRAK && x.t[AKW_GODZ - 4] == -350, "3 godziny bez pradu to przerwa na wykresie"); }
  t[7] = NAN; sek(3600 * 30);
  r->zapisz_historie(); start(); sek(20);
  sprawdz(wykres(3).t[AKW_GODZ - 1] == AKW_BRAK && wykres(3).t[AKW_GODZ - 10] == AKW_BRAK && godzin(3) > 0, "odlaczony czujnik: stare godziny na swoim miejscu, dalej przerwa");
  sprawdz(r->wykonaj(P_REK_HIST, 0, 4, "test") && godzin(4) == 0 && godzin(0) > 0, "czyszczenie samego cisnienia");
  start(); sek(1);
  sprawdz(godzin(4) == 1, "wyczyszczone nie wraca po restarcie (jest tylko nowy pomiar)");
  sprawdz(!r->wykonaj(P_REK_HIST, 0, REK_OT0 + REK_OT_ILE, "test"), "nieznany punkt odrzucony");
  sprawdz(godzin(REK_OT0) == 0, "bez OpenTherm nie ma wykresu cisnien w kanalach");
  auto ot = [] { RekOt o{}; o.cisn_naw = 90, o.cisn_wyw = 64, o.nawiew = INT16_MIN, o.flagi = 1; return o; };
  r->ot_pelne = ot; sek(3600 * 3); r->zapisz_historie(); start(); sek(1);
  sprawdz(godzin(REK_OT0) >= 3 && wykres(REK_OT0).t[AKW_GODZ - 2] == 900 && wykres(REK_OT0 + 1).t[AKW_GODZ - 2] == 640, "cisnienia w kanalach pamietane po restarcie");
  sprawdz(godzin(REK_OT0 + 2) == 0, "brak odczytu przeplywu to nie zero");
  czas += 9 * 86400; sek(20);
  sprawdz(godzin(0) == 1, "po 9 dniach przerwy zostaje tylko biezaca godzina");
  sek(3600 * 24 * 8);
  sprawdz(godzin(0) == AKW_GODZ && godzin(4) == AKW_GODZ, "pelne 7 dni");
  puts("WSZYSTKO OK");
}
