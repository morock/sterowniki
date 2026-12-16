// =====================================================================
//  EspTool Pogodynka - obliczenia pogodowe, trendy, jasność, dioda
// =====================================================================
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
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

inline void napraw_pamiec_lvgl() {
  void *p = lv_malloc_core(16);
  if (p) lv_free_core(p);
}

static const int CZUJNIKI = 2;
// nazwy czujników (z substitutions: nazwa1 / nazwa2) - ustawiane w on_boot
inline const char *NAZWY[CZUJNIKI] = {"Czujnik 1", "Czujnik 2"};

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
    int i = poz_[s];
    t_[s][i] = t;
    h_[s][i] = h;
    poz_[s] = (i + 1) % N;
    if (ile_[s] < N) ile_[s]++;
  }
  // zmiana na godzinę (albo od najstarszej próbki, gdy jest ich co najmniej 30)
  float zmiana(int s, bool wilg) const {
    if (s < 0 || s >= CZUJNIKI || ile_[s] < 30) return NAN;
    int ost = (poz_[s] + N - 1) % N;
    int naj = ile_[s] < N ? 0 : poz_[s];
    const float *v = wilg ? h_[s] : t_[s];
    if (std::isnan(v[ost]) || std::isnan(v[naj])) return NAN;
    return (v[ost] - v[naj]) * 60.0f / (float) (ile_[s] - 1);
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
  float t_[CZUJNIKI][N] = {}, h_[CZUJNIKI][N] = {};
  int poz_[CZUJNIKI] = {0, 0}, ile_[CZUJNIKI] = {0, 0};
};
inline Trendy trendy;

// ---------------------------------------------------------------------
//  Automatyczna jasność z fotorezystora (GPIO34)
//  Na płytce CYD: im jaśniej, tym NIŻSZE napięcie.
// ---------------------------------------------------------------------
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
  s += (m & 4) ? "zamiana XY" : "XY";
  if (m & 1) s += ", odbicie X";
  if (m & 2) s += ", odbicie Y";
  return s;
}

// ---------- Profile kolorów ekranu ST7796 (gamma, napięcia) ----------
// Sterownik mipi_spi wysyła tylko podstawową inicjalizację ST7796, bez gammy i ustawień
// zasilania. Na części ekranów 3,5" kolory uciekają wtedy w niebieski. Profile 2 i 3 dosyłają
// pełne ustawienia znane z bibliotek TFT_eSPI i LovyanGFX. Profil 1 = to, co ustawia ESPHome
// (powrót do niego wymaga restartu, bo ekranu nie da się wtedy przywrócić bez resetu).
template<typename D> struct LcdDostep : public D {
  static void cmd(D *d, uint8_t c, const uint8_t *b, size_t n) {
    void (D::*f)(uint8_t, const uint8_t *, size_t) = &LcdDostep::write_command_;
    (d->*f)(c, b, n);
  }
};

template<typename D> void lcd_profil(D *d, int profil) {
  if (profil <= 0) return;
  // komenda, liczba bajtów, bajty...
  static const uint8_t P_TFTESPI[] = {
    0xF0, 1, 0xC3,  0xF0, 1, 0x96,
    0xE8, 8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33,
    0xC1, 1, 0x06,  0xC2, 1, 0xA7,  0xC5, 1, 0x18,
    0xE0, 14, 0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B,
    0xE1, 14, 0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B,
    0xF0, 1, 0x3C,  0xF0, 1, 0x69,
  };
  static const uint8_t P_LOVYAN[] = {
    0xF0, 1, 0xC3,  0xF0, 1, 0x96,
    0xB7, 1, 0xC6,  0xC0, 2, 0x80, 0x45,  0xC1, 1, 0x13,  0xC2, 1, 0xA7,  0xC5, 1, 0x0A,
    0xE8, 8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33,
    0xE0, 14, 0xF0, 0x06, 0x0B, 0x07, 0x06, 0x05, 0x2E, 0x33, 0x47, 0x3A, 0x17, 0x16, 0x2E, 0x31,
    0xE1, 14, 0xF0, 0x09, 0x0D, 0x09, 0x08, 0x23, 0x2E, 0x33, 0x46, 0x38, 0x13, 0x13, 0x2C, 0x32,
    0xF0, 1, 0x3C,  0xF0, 1, 0x69,
  };
  const uint8_t *s = profil == 1 ? P_TFTESPI : P_LOVYAN;
  size_t len = profil == 1 ? sizeof(P_TFTESPI) : sizeof(P_LOVYAN);
  size_t i = 0;
  while (i + 2 <= len) {
    uint8_t c = s[i], n = s[i + 1];
    uint8_t buf[16];
    for (uint8_t k = 0; k < n && k < sizeof(buf); k++) buf[k] = s[i + 2 + k];
    LcdDostep<D>::cmd(d, c, buf, n);
    i += 2 + n;
  }
}

}  // namespace pogoda
