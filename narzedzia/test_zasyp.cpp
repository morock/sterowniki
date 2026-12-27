// Test zasypu i pytania "co z tym, co pokazuje licznik" (v0.72). kociol.h bez części sprzętowej:
// sed '/#include "\(dziennik\|historia\|pamiec\|wejscia\|esp_system\)\.h"/d' firmware/moduly/kociol.h > /tmp/kociol_test.h
// g++ -std=c++17 -w -fsanitize=address,undefined -I /tmp -I narzedzia/zaslepki -I firmware/moduly narzedzia/test_zasyp.cpp -o /tmp/t && ASAN_OPTIONS=detect_leaks=0 /tmp/t
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include "nvs.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#define ESP_LOGI(...) ((void) 0)
#define ESP_LOGW(...) ((void) 0)
#define ESP_LOGE(...) ((void) 0)
#define ESP_LOGD(...) ((void) 0)
uint32_t esphome::zegar = 1000;
enum { ESP_RST_SW = 3 };
static int esp_reset_reason() { return 0; }
namespace pogoda {
enum Kat { K_INFO, K_OK, K_UWAGA, K_ALARM, K_CYKL };
static const int DS_PIERWSZY = 2;
static const char *const SD_KATALOG = "/sd";
struct Probka { bool t_ok = false, h_ok = false; float tavg = 0, havg = 0; };
struct { Probka zapytaj(int, uint32_t, uint32_t) { return {}; } } historia;
struct { bool ok() { return false; } void dopisz(const std::string &, const std::string &, const char *) {} } sd;
struct { int otworz(const char *n, nvs_open_mode_t t, nvs_handle_t *h) { return nvs_open(n, t, h); } } pamiec;
}
#include "kociol_test.h"
using namespace kolaj;
static int zle = 0;
static void ma(bool ok, const char *co) { printf("%s %s\n", ok ? "OK  " : "BLAD", co); zle += !ok; }
static bool ok(float a, float b) { return fabsf(a - b) < 0.02f; }
static uint32_t ms = 1000;
static void podaj(int ile) {
  while (ile--) { koc.zdarzenie(true, true, ms += 60000); koc.zdarzenie(false, true, ms += 2000); }
}
static void od_nowa(float g) {
  koc = {};
  koc.init();
  koc.ust.metoda = 1;
  koc.ust.g_imp = g;
  koc.tick(1798300000, true, ms);
}
int main() {
  od_nowa(30);
  ma(koc.nieuzywany(), "nowy modul: nie ma o co pytac");
  koc.zasobnik_pusty();
  koc.zaladuj(20);
  ma(!koc.nieuzywany() && ok(koc.s->zasobnik_kg, 20) && ok(koc.d->cal_kg, 20), "pierwszy zasyp");

  // na plusie: licznik 0,5 kg, a w zasobniku pusto (historia z 27.12)
  podaj(650);
  ma(ok(koc.s->zasobnik_kg, 0.5f), "licznik pokazuje 0,5 kg");
  ma(ok(koc.po_zasypie(25), 25.5f), "zapowiedz: do reszty 25,5 kg");
  float w = koc.zasyp_wynik();
  ma(ok(w, 20000.0f / 650), "porcja z poprzedniego zasypu");
  koc.zasobnik_pusty();
  koc.zaladuj(25);
  ma(ok(koc.s->zasobnik_kg, 25) && ok(koc.s->zal[0].zostalo, 25) && ok(koc.s->zal[1].zostalo, 0), "byl pusty: 25,0 kg, stary zasyp spalony");
  ma(ok(koc.d->cal_kg, 25) && koc.d->cal_imp == 0, "nowy pomiar porcji od zera");

  // na plusie, do reszty
  podaj(500);
  koc.zaladuj(10);
  ma(ok(koc.s->zasobnik_kg, 20) && ok(koc.d->cal_kg, 35) && koc.d->cal_imp == 500, "do reszty: pomiar trwa dalej");

  // na minusie
  koc.ustaw_stan(0);
  podaj(100);
  ma(ok(koc.s->zasobnik_kg, -3), "licznik na minusie: -3 kg");
  ma(ok(koc.po_zasypie(25, true), 22) && ok(koc.po_zasypie(25), 25), "zapowiedz: odejmij 22 kg, bez odejmowania 25 kg");
  const float cal = koc.d->cal_kg;
  koc.zaladuj(25, true);
  ma(ok(koc.s->zasobnik_kg, 22) && ok(koc.s->zal[0].kg, 25) && ok(koc.s->zal[0].zostalo, 22), "odejmij: w zasobniku 22, zasyp zapisany jako 25");
  ma(ok(koc.d->cal_kg, cal + 25), "do pomiaru porcji wchodzi caly zasyp");
  koc.usun_zaladunek(0);
  ma(ok(koc.s->zasobnik_kg, 0), "usuniecie takiego zasypu zostawia zero");

  koc.ustaw_stan(0);
  podaj(100);
  koc.zaladuj(2, true);
  ma(ok(koc.s->zasobnik_kg, -1) && ok(koc.s->zal[0].zostalo, 0), "zasyp mniejszy niz minus: zostaje -1 kg");
  koc.zaladuj(5);
  ma(ok(koc.s->zasobnik_kg, 5), "zwykle dodanie z panelu WWW: minus przepada jak dotad");
  puts(zle ? "SA BLEDY" : "wszystko dobrze");
  return zle != 0;
}
