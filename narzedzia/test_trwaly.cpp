// Test trwałych wykresów i wniosków o Wi-Fi (firmware/moduly/trwaly.h), NVS udawany w pamięci:
//   g++ -std=c++17 -I narzedzia/zaslepki -o test_trwaly narzedzia/test_trwaly.cpp && ./test_trwaly
#include <cstdio>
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
  int dziura = 0;
  for (int i = WYK_PUNKTOW - 10; i < WYK_PUNKTOW; i++) dziura += !b.z.w[i];
  sprawdz(dziura >= 5 && dziura <= 7, "godzina przerwy zostaje pusta");
  Modul c(T0);
  nvs_dane.clear();
  for (int d = 0; d < 6; d++) c.min(18 * 60, -62), c.min(6 * 60, -74);
  w = c.z.wnioski();
  sprawdz(w.slaba_pora == 3 && fabsf(w.pora[3] + 74) < 1.5f, "wieczorem slabiej");
  c.min(24 * 60, -78);
  w = c.z.wnioski();
  sprawdz(w.wczesniej - w.doba > 8, "ostatnia doba slabsza");
  int16_t mv[WYK_PUNKTOW] = {}, mv2[WYK_PUNKTOW] = {};
  uint8_t p[WYK_PUNKTOW] = {}, p2[WYK_PUNKTOW] = {};
  for (int i = 0; i < WYK_PUNKTOW; i++) mv[i] = 3000 + i, p[i] = 1 + i % 100;
  mv2[WYK_PUNKTOW - 1] = 4000, p2[WYK_PUNKTOW - 1] = 50;
  sprawdz(wyk_zapisz("bateria", T0, mv, p) && wyk_wczytaj("bateria", T0 + 1800, mv2, p2) == WYK_PUNKTOW - 3 && mv2[WYK_PUNKTOW - 1] == 4000 && mv2[WYK_PUNKTOW - 4] == 3000 + WYK_PUNKTOW - 1, "bateria: punkty przesuniete o pol godziny, nowe zostaja");
  sprawdz(wyk_wczytaj("bateria", T0 - 9999, mv2, p2) == 0, "zegar cofniety: nic nie wczytuje");
  puts("Wszystko dobrze");
}
