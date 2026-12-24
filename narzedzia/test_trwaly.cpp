// Test trwałych wykresów i wniosków o Wi-Fi (firmware/moduly/trwaly.h), NVS udawany w pamięci:
//   g++ -std=c++17 -I narzedzia/zaslepki -o test_trwaly narzedzia/test_trwaly.cpp && ./test_trwaly
#include <cstdio>
#include <memory>
#include <string>
#include "../firmware/moduly/trwaly.h"
using namespace kolaj;
static int nr = 0;
static void sprawdz(bool ok, const char *co) {
  printf("%2d %s %s\n", ++nr, ok ? "OK  " : "BLAD", co);
  if (!ok) exit(1);
}
struct Modul {
  Zasieg z;
  uint32_t ms = 1000;
  time_t t;
  explicit Modul(time_t start) : t(start) {}
  void min(int m, float dbm) { for (int i = 0; i < m * 60; i++) ms += 1000, t++, z.tick(t, ms > 20000, ms, dbm); }
};
int main() {
  setenv("TZ", "UTC", 1);
  const time_t T0 = 1800000000 / 86400 * 86400;
  Modul a(T0);
  a.min(24 * 60, -60);
  sprawdz(fabsf(a.z.wnioski().srednio + 60) < 0.1f && a.z.wnioski().rozlaczen == 0, "dobry zasieg, bez rozlaczen");
  a.min(1, NAN);
  a.min(60, -60);
  a.min(30, NAN);
  a.min(60, -60);
  WnioskiWifi w = a.z.wnioski();
  sprawdz(w.rozlaczen == 2 && w.bez_sieci >= 2 && w.bez_sieci <= 3, "krotkie i dlugie rozlaczenie");
  a.z.zapisz();
  Modul b(a.t + 3600);  // godzina wyłączony, restart
  b.min(5, -70);
  sprawdz(b.z.wnioski().punktow > 145, "wykres wrocil po restarcie");
  uint8_t os[10];
  int dziura = 0;
  b.z.w.widok(10, 1, nullptr, os, ZAS_ROZL);
  for (uint8_t x : os) dziura += !x;
  sprawdz(dziura >= 5 && dziura <= 7, "godzina przerwy zostaje pusta");
  Modul c(T0);
  nvs_dane.clear();
  for (int d = 0; d < 6; d++) c.min(18 * 60, -62), c.min(6 * 60, -74);
  w = c.z.wnioski();
  sprawdz(w.slaba_pora == 3 && fabsf(w.pora[3] + 74) < 1.5f, "wieczorem slabiej");
  c.min(24 * 60, -78);
  w = c.z.wnioski();
  sprawdz(w.wczesniej - w.doba > 8, "ostatnia doba slabsza");
  // bateria: 35 dni z restartami co 20 godzin, każdy punkt = numer dziesięciominutówki
  nvs_dane.clear();
  static int16_t mv[5000];
  static uint8_t p[5000];
  time_t t = T0;
  auto wartosc = [](time_t c) { return (int16_t) (1 + c / 600 % 5000); };
  auto w1 = std::make_unique<WykDni>("bateria", true);
  uint32_t ms = 0;
  for (int i = 0; i < 35 * 144; i++, t += 600, ms += 600000) {
    if (i % 120 == 7) w1->zapisz(), w1 = std::make_unique<WykDni>("bateria", true), ms = 0;
    if (ms) w1->ustal(t, ms);  // pierwszy punkt po starcie jeszcze bez zegara
    w1->dodaj(wartosc(t), 50, t, ms);
  }
  t -= 600;
  auto zgodne = [&](const WykDni &x, int ile, int krok) {
    const int n = x.widok(ile, krok, mv, p);
    int zle = 0;
    for (int i = 0; i < ile; i++) zle += p[i] != 50 || std::abs(mv[i] - wartosc(t - (time_t) (ile - 1 - i) * krok * 600)) > 1;
    printf("   punktow %d, zlych %d\n", n, zle);
    return n == ile && !zle;
  };
  sprawdz(zgodne(*w1, 144, 1) && zgodne(*w1, 1008, 1) && zgodne(*w1, 4320, 1), "bateria: 24 h, 7 i 30 dni co 10 minut");
  sprawdz(zgodne(*w1, 540, 8) && zgodne(*w1, 504, 2), "i rzadziej, na ekran");
  size_t zajete = 0;
  for (auto &x : nvs_dane["kolaj_wyk"]) zajete += x.second.size();
  sprawdz(nvs_dane["kolaj_wyk"].size() == 31 && zajete < 14000, ("zapis: 31 dni, " + std::to_string(zajete) + " B").c_str());
  nvs_zapisow = nvs_odczytow = 0;
  for (int i = 0; i < 144; i++) w1->dodaj(1, 1, t += 600, ms += 600000);
  sprawdz(nvs_zapisow <= 26 && nvs_odczytow < 4, "doba: zapis co godzine");
  const uint32_t zm = w1->zmian;
  w1->dodaj(9, 9, t - 7200, ms);
  sprawdz(w1->zmian == zm, "zegar lekko cofniety: nic nie nadpisuje");
  // dawny zapis z 0.48-0.51: 7 dni razem
  for (bool zepsute : {false, true}) {
    nvs_dane.clear();
    struct { uint32_t m, ile; int64_t czas; int16_t a[1008]; uint8_t b[1008]; } st{0x57594B31, 1008, t, {}, {}};
    static_assert(offsetof(decltype(st), b) == 16 + 2016);
    for (int i = 0; i < 1008; i++) st.a[i] = wartosc(t - (time_t) (1007 - i) * 600), st.b[i] = 50;
    nvs_dane["kolaj_wyk"]["bateria"] = std::string((const char *) &st, 16 + 3024);
    nvs_zepsute = zepsute;
    WykDni n("bateria", true);
    n.dodaj(wartosc(t), 50, 0, 20000);
    n.ustal(t, 30000);
    if (zepsute) sprawdz(nvs_dane["kolaj_wyk"].count("bateria"), "pelny flash: stary zapis zostaje");
    else sprawdz(zgodne(n, 1008, 1) && !nvs_dane["kolaj_wyk"].count("bateria"), "stary zapis przechodzi na dni bez strat");
    nvs_zepsute = false;
  }
  // bez zegara: ostatnie 24 h, a po ustawieniu właściwe godziny
  nvs_dane.clear();
  WykDni bz("bateria", true);
  for (int i = 0; i < 200; i++) bz.dodaj(i + 1, 50, 0, i * 600000u);
  sprawdz(bz.widok(144, 1, mv, p) == 144 && mv[143] == 200 && mv[0] == 57, "bez zegara: ostatnia doba");
  bz.ustal(T0 + 5000, 199 * 600000u + 60000);
  sprawdz(bz.widok(144, 1, mv, p) >= 143 && std::abs(mv[143] - 200) <= 1, "zegar ustawiony: punkty zostaja");
  puts("Wszystko dobrze");
}
