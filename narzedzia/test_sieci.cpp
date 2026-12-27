// Sieci Wi-Fi: kasowanie osobnego zapisu ESPHome (telefon, USB) po dopisaniu sieci do listy modułu.
// Kod jest wycięty z uklad.h (cały nagłówek potrzebuje ESP-IDF):
// sed -n '/static std::string z_instalacji(/,/^  }$/p; /static void z_instalacji_usun(/,/^  }$/p; /int wczytaj_sieci()/,/^  static void ustaw/p' firmware/moduly/uklad.h | sed '$d' > /tmp/sieci.inc
// g++ -std=c++17 -w -I narzedzia/zaslepki_uklad -I narzedzia/zaslepki -I /tmp narzedzia/test_sieci.cpp -o t && ./t
#include <cstdint>
#include <initializer_list>
#include <cstdio>
#include <memory>
#include "pogoda.h"
static const int SIECI = 3;
struct SiecWifi { char ssid[33], haslo[65]; };
struct Uklad {
  SiecWifi sieci[SIECI] = {};
#include "sieci.inc"
  static void ustaw(char *cel, size_t ile, const std::string &t) { memset(cel, 0, ile); strncpy(cel, t.c_str(), ile - 1); }
  bool zepsute = false;
  bool zapisz_sieci_() {
    if (zepsute) return false;
    nvs_handle_t h; nvs_open("kolaj_wifi", NVS_READWRITE, &h); nvs_set_blob(h, "sieci", sieci, sizeof(sieci)); nvs_close(h); return true;
  }
  void usun_siec_(const std::string &x) {
    SiecWifi n[SIECI] = {}; int k = 0;
    for (auto &s : sieci) if (s.ssid[0] && x != s.ssid) n[k++] = s;
    memcpy(sieci, n, sizeof(n));
  }
} uklad;
static int zle = 0;
static void spr(const char *co, bool ok) { printf("%s  %s\n", ok ? "ok " : "ZLE", co); zle += !ok; }
static void zapisz(uint32_t k, const char *s, const char *p) {
  char z[98] = {}; strcpy(z, s); strcpy(z + 33, p);
  nvs_handle_t h; nvs_open("esphome", NVS_READWRITE, &h); nvs_set_blob(h, std::to_string(k).c_str(), z, 98); nvs_commit(h); nvs_close(h);
}
static bool jest(uint32_t k) {
  char z[98]; size_t n = 98; nvs_handle_t h; nvs_open("esphome", NVS_READWRITE, &h);
  bool w = nvs_get_blob(h, std::to_string(k).c_str(), z, &n) == ESP_OK; nvs_close(h); return w;
}
int main() {
  const uint32_t H = 4163098087UL, P = 88491487UL;
  zapisz(H, "A", "haslo-a1"); zapisz(P, "A", "haslo-a1");
  uklad.skasuj_zapis_esphome("A", "haslo-a1", H);
  spr("sieci nie ma na liscie: zapis zostaje", jest(H) && jest(P));
  uklad.dodaj_siec("A", "stare");
  uklad.skasuj_zapis_esphome("A", "haslo-a1", H);
  spr("na liscie stare haslo: zapis zostaje", jest(H));
  spr("nowe haslo: trzeba dopisac", uklad.nowa_siec("A", "haslo-a1"));
  uklad.dodaj_siec("A", "haslo-a1");
  spr("juz dopisana", !uklad.nowa_siec("A", "haslo-a1"));
  zapisz(P, "B", "haslo-b1");
  uklad.skasuj_zapis_esphome("A", "haslo-a1", H);
  spr("skasowany zapis tej samej sieci", !jest(H));
  spr("inna, dopiero podana siec zostaje", jest(P));
  uklad.dodaj_siec("B", "haslo-b1");
  uklad.skasuj_zapis_esphome("B", "haslo-b1", H);
  spr("po polaczeniu z nia tez znika", !jest(P));
  spr("lista ma obie", uklad.zapisana("A") && uklad.zapisana("B") && uklad.wczytaj_sieci() == 2);
  zapisz(H, "C", "haslo-c1"); uklad.zepsute = true; uklad.dodaj_siec("C", "haslo-c1");
  uklad.skasuj_zapis_esphome("C", "haslo-c1", H);
  spr("lista nie zapisala sie we flashu: zapis zostaje", jest(H));
  printf(zle ? "BLEDY: %d\n" : "Wszystko dobrze\n", zle);
  return zle != 0;
}
