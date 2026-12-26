// =====================================================================
//  EspTool Pogodynka - obliczenia pogodowe, trendy, jasność, dioda
// =====================================================================
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include "jezyk.h"
#include "esphome/core/helpers.h"
#include "lvgl.h"

// Alokator pamięci LVGL z ESPHome (lvgl_esphome.cpp). Na ESP32 bez PSRAM
// bufory rysowania liter są szukane w PSRAM, dopóki pierwszy przydział przez
// lv_malloc_core się nie powiedzie dopiero z drugiej próby (wtedy alokator
// przełącza się na zwykły RAM). Wywołanie tego raz na starcie robi to
// przełączenie - bez tego duże czcionki zgłaszają "Failed to allocate".
extern "C" void *lv_malloc_core(size_t size);
extern "C" void lv_free_core(void *ptr);

namespace pogoda {

// Czas lokalny -> time_t. mktime() z biblioteki C nie zna strefy ustawionej w ESPHome
// (liczy jak UTC), dlatego przesunięcie bierzemy z localtime_r().
inline time_t jako_utc(const struct tm &a) {
  int y = a.tm_year + 1900, m = a.tm_mon + 1;
  y -= m <= 2;
  const int era = y / 400, yoe = y - era * 400;
  const int doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + a.tm_mday - 1;
  const int32_t dni = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
  return (time_t) dni * 86400 + a.tm_hour * 3600 + a.tm_min * 60 + a.tm_sec;
}
inline time_t z_lokalnego(const struct tm &a) {
  const time_t u = jako_utc(a);
  time_t t = u;
  for (int i = 0; i < 2; i++) {  // drugi raz na wypadek zmiany czasu w pobliżu
    struct tm b;
    localtime_r(&t, &b);
    t = u - (jako_utc(b) - t);
  }
  return t;
}

inline void napraw_pamiec_lvgl() {
  void *p = lv_malloc_core(16);
  if (p) lv_free_core(p);
}

// 0, 1 = DHT22 (temperatura + wilgotność), 2..5 = DS18B20 (tylko temperatura)
static const int CZUJNIKI = 6;
static const int DS_PIERWSZY = 2;
// Czcionka ekranu nie ma polskich liter - zamiast kwadracików litery bez ogonków.
inline std::string bez_ogonkow(std::string s) {
  static const char *const Z[][2] = {{"ą", "a"}, {"ć", "c"}, {"ę", "e"}, {"ł", "l"}, {"ń", "n"}, {"ó", "o"},
                                     {"ś", "s"}, {"ź", "z"}, {"ż", "z"}, {"Ą", "A"}, {"Ć", "C"}, {"Ę", "E"},
                                     {"Ł", "L"}, {"Ń", "N"}, {"Ó", "O"}, {"Ś", "S"}, {"Ź", "Z"}, {"Ż", "Z"}};
  for (auto &z : Z)
    for (size_t i; (i = s.find(z[0])) != std::string::npos;) s.replace(i, 2, z[1]);
  return s;
}

// nazwy czujników (z substitutions: nazwa1, nazwa2, ds1..ds4) - ustawiane w on_boot
inline const char *NAZWY[CZUJNIKI] = {"Czujnik 1", "Czujnik 2", "DS1", "DS2", "DS3", "DS4"};

// Punkt rosy (wzór Magnusa), °C
inline float punkt_rosy(float t, float h) {
  if (std::isnan(t) || std::isnan(h) || h <= 0) return NAN;
  const float a = 17.62f, b = 243.12f;
  float g = logf(h / 100.0f) + a * t / (b + t);
  return b * g / (a - g);
}

// Wilgotność bezwzględna, g/m3
inline float wilg_bezwzgledna(float t, float h) {
  if (std::isnan(t) || std::isnan(h)) return NAN;
  float ps = 6.112f * expf(17.62f * t / (243.12f + t));  // ciśnienie nasycenia, hPa
  return 216.7f * (h / 100.0f * ps) / (273.15f + t);
}

// ---------------------------------------------------------------------
//  Trend: porównanie z odczytem sprzed godziny (próbki co minutę)
// ---------------------------------------------------------------------
class Trendy {
 public:
  static const int N = 61;
  void dodaj(int s, float t, float h) {
    if (s < 0 || s >= CZUJNIKI) return;
    Probki *&p = p_[s];
    if (!p) {  // czujnik bez żadnego odczytu nie zajmuje pamięci
      if (std::isnan(t) && std::isnan(h)) return;
      p = (Probki *) calloc(1, sizeof(Probki));
      if (!p) return;
    }
    p->t[p->poz] = t;
    p->h[p->poz] = h;
    p->poz = (p->poz + 1) % N;
    if (p->ile < N) p->ile++;
  }
  // zmiana na godzinę (albo od najstarszej próbki, gdy jest ich co najmniej 30)
  float zmiana(int s, bool wilg) const {
    if (s < 0 || s >= CZUJNIKI || !p_[s] || p_[s]->ile < 30) return NAN;
    const Probki &p = *p_[s];
    int ost = (p.poz + N - 1) % N;
    int naj = p.ile < N ? 0 : p.poz;
    const float *v = wilg ? p.h : p.t;
    if (std::isnan(v[ost]) || std::isnan(v[naj])) return NAN;
    return (v[ost] - v[naj]) * 60.0f / (float) (p.ile - 1);
  }
  // symbol strzałki + kolor (próg: 0,3°C/h albo 2%/h)
  const char *symbol(int s, bool wilg, uint32_t &kolor) const {
    float d = zmiana(s, wilg);
    float prog = wilg ? 2.0f : 0.3f;
    if (std::isnan(d)) { kolor = 0x56606B; return ""; }
    if (d > prog) { kolor = wilg ? 0x8FD3FF : 0xFF9F80; return LV_SYMBOL_UP; }
    if (d < -prog) { kolor = wilg ? 0x4FA3FF : 0x80C8FF; return LV_SYMBOL_DOWN; }
    kolor = 0x56606B;
    return LV_SYMBOL_MINUS;
  }

 private:
  struct Probki {
    float t[N], h[N];
    int poz, ile;
  };
  Probki *p_[CZUJNIKI] = {};
};
inline Trendy trendy;

// ---------------------------------------------------------------------
//  Automatyczna jasność z fotorezystora (GPIO34)
//  Na płytce CYD: im jaśniej, tym NIŻSZE napięcie.
// ---------------------------------------------------------------------
// v0.46: oszczedzanie.h - przygaszony ekran (najwyżej tyle %, 0 = zwykła jasność) i kto gasi ekran
inline uint8_t przygaszony = 0;
inline bool gasi_sam = false;
inline void (*po_wroc)() = nullptr;  // v0.64: dokąd "Wroc" z Informacji i Dziennika; pusty = ekran główny
inline bool zostan = false;  // v0.63: ekran zostaje mimo 90 s bez dotyku (monitor sieci)
inline float jasnosc_auto(float v, float v_jasno, float v_ciemno, float min_proc, float max_proc) {
  if (std::isnan(v)) return max_proc;
  if (v_ciemno <= v_jasno + 0.01f) v_ciemno = v_jasno + 0.01f;
  if (v <= v_jasno) return max_proc;
  if (v >= v_ciemno) return min_proc;
  float f = (v - v_jasno) / (v_ciemno - v_jasno);
  return max_proc + (min_proc - max_proc) * f;
}

// ---------------------------------------------------------------------
//  Dioda RGB - sygnalizacja stanu
//   czerwona  - brak Wi-Fi
//   żółta     - Wi-Fi jest, brak Home Assistant
//   fioletowa - brak odczytu z czujnika DHT
//   zgaszona  - wszystko w porządku
// ---------------------------------------------------------------------
inline uint32_t kolor_diody(bool wifi, bool ha, bool czujniki_ok) {
  if (!wifi) return 0xFF0000;
  if (!ha) return 0xFFA000;
  if (!czujniki_ok) return 0xA000FF;
  return 0;
}

// Czy wersja "a" jest nowsza niż "b" ("0.12.1" > "0.12" > "0.07")
inline bool nowsza_wersja(const char *a, const char *b) {
  int x[3] = {0, 0, 0}, y[3] = {0, 0, 0};
  sscanf(a, "%d.%d.%d", &x[0], &x[1], &x[2]);
  sscanf(b, "%d.%d.%d", &y[0], &y[1], &y[2]);
  for (int i = 0; i < 3; i++)
    if (x[i] != y[i]) return x[i] > y[i];
  return false;
}

// Tekst min/max na kafelek: "max 23.4  min 18.1"
inline std::string minmax_txt(bool ok, float mx, float mn, bool wilg) {
  if (!ok) return "max --  min --";
  const char *f = wilg ? "max %.0f  min %.0f" : "max %.1f  min %.1f";
  return esphome::str_sprintf(f, mx, mn);
}

// Opis trybu dotyku (8 wariantów: zamiana osi x odbicie X x odbicie Y)
inline std::string opis_dotyku(int m) {
  std::string s = esphome::str_sprintf("%d/8: ", m + 1);
  s += (m & 4) ? TL("zamiana XY") : "XY";
  if (m & 1) s += TL(", odbicie X");
  if (m & 2) s += TL(", odbicie Y");
  return s;
}

// Głośność 0..100 % -> wypełnienie PWM głośnika (rtttl gain).
// Skala logarytmiczna 40 dB: 100 % = 0 dB (wypełnienie 50 %), 10 % = -36 dB.
// Amplituda tonu podstawowego fali prostokątnej ~ sin(pi * wypełnienie).
inline float glosnosc_pwm(float v) {
  if (std::isnan(v) || v <= 0.0f) return 0.0f;
  if (v > 100.0f) v = 100.0f;
  float a = powf(10.0f, (v - 100.0f) / 100.0f * 40.0f / 20.0f);
  return asinf(a) / 3.14159265f;
}

}  // namespace pogoda
