// Próba odbiornika GPS (NEO-6M i podobne) na CYD 2,8": odczyt NMEA, wykrywanie pinu i prędkości, ekran.
// Część bez ESP sprawdza narzedzia/test_gps.cpp. Gdy GPS się sprawdzi, odczyt trafi do wspólnego programu.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace gps {

struct Satelita {
  char system;  // 'P' GPS, 'L' GLONASS, 'A' Galileo, 'B' BeiDou...
  int nr, sila;  // sila: dBHz, -1 = widać go tylko w rozkładzie, bez sygnału
};

struct Dane {
  bool pozycja = false;
  int tryb = 1;  // 1 brak, 2 = 2D, 3 = 3D
  double szer = NAN, dlug = NAN;
  float wys = NAN, predk = NAN, kurs = NAN, hdop = NAN;
  int uzyte = 0;
  int rok = 0, mies = 0, dzien = 0, sek_dnia = -1;  // UTC
  std::vector<Satelita> sat, zbierane;
  uint32_t zdan = 0, zlych = 0, ubx = 0;
  uint32_t ostatnie = 0;  // ms ostatniego dobrego zdania
  uint32_t fix_po = 0;    // s od pierwszego zdania do pozycji
  uint32_t pierwsze = 0;
  float predk_max = 0;
  std::string surowe[6];  // najnowsze na końcu
};

// $GPGGA,...*5C: suma XOR między $ a *
inline bool suma_ok(const std::string &z) {
  const size_t g = z.rfind('*');
  if (z.size() < 9 || z[0] != '$' || g == std::string::npos || g + 3 != z.size()) return false;
  if (!isxdigit((uint8_t) z[g + 1]) || !isxdigit((uint8_t) z[g + 2])) return false;
  uint8_t s = 0;
  for (size_t i = 1; i < g; i++) s ^= (uint8_t) z[i];
  return s == strtoul(z.c_str() + g + 1, nullptr, 16);
}
inline std::vector<std::string> pola(const std::string &z) {
  std::vector<std::string> w;
  const size_t k = z.rfind('*');
  size_t a = 1;
  for (size_t i = 1; i <= k; i++)
    if (i == k || z[i] == ',') w.push_back(z.substr(a, i - a)), a = i + 1;
  return w;
}
inline float liczba(const std::string &t) { return t.empty() ? NAN : strtof(t.c_str(), nullptr); }
// ddmm.mmmm, N/S/E/W -> stopnie
inline double stopnie(const std::string &t, const std::string &strona) {
  if (t.empty() || strona.empty()) return NAN;
  const double v = strtod(t.c_str(), nullptr), d = std::floor(v / 100);
  const double w = d + (v - d * 100) / 60;
  return strona[0] == 'S' || strona[0] == 'W' ? -w : w;
}
inline int godzina(const std::string &t) {
  if (t.size() < 6) return -1;
  for (int i = 0; i < 6; i++) if (!isdigit((uint8_t) t[i])) return -1;
  const int n = atoi(t.substr(0, 6).c_str());
  return n / 10000 * 3600 + n / 100 % 100 * 60 + n % 100;
}

inline bool zdanie(Dane &d, const std::string &z, uint32_t ms) {
  if (!suma_ok(z)) {
    d.zlych++;
    return false;
  }
  d.zdan++;
  d.ostatnie = ms;
  if (d.zdan == 1) d.pierwsze = ms;
  for (int i = 0; i < 5; i++) d.surowe[i].swap(d.surowe[i + 1]);
  d.surowe[5] = z;
  const auto p = pola(z);
  if (p[0].size() != 5) return true;  // zdania producenta, np. $PUBX
  const std::string typ = p[0].substr(2);
  if (typ == "GGA" && p.size() >= 10) {
    const int g = godzina(p[1]);
    if (g >= 0) d.sek_dnia = g;
    d.pozycja = atoi(p[6].c_str()) > 0 && !p[2].empty() && !p[4].empty();
    d.uzyte = atoi(p[7].c_str());
    d.hdop = d.pozycja ? liczba(p[8]) : NAN;
    d.wys = d.pozycja ? liczba(p[9]) : NAN;
    if (d.pozycja) {
      d.szer = stopnie(p[2], p[3]), d.dlug = stopnie(p[4], p[5]);
      if (!d.fix_po) d.fix_po = std::max<uint32_t>(1, (ms - d.pierwsze) / 1000);
    }
  } else if (typ == "RMC" && p.size() >= 10) {
    const int g = godzina(p[1]);
    if (g >= 0) d.sek_dnia = g;
    const bool ok = p[2] == "A";
    d.predk = ok && !p[7].empty() ? liczba(p[7]) * 1.852f : NAN;
    d.kurs = ok ? liczba(p[8]) : NAN;
    if (ok && d.predk > d.predk_max) d.predk_max = d.predk;
    if (p[9].size() == 6) {
      const int n = atoi(p[9].c_str());
      d.dzien = n / 10000, d.mies = n / 100 % 100, d.rok = 2000 + n % 100;
    }
  } else if (typ == "GSA" && p.size() >= 3) {
    d.tryb = std::clamp(atoi(p[2].c_str()), 1, 3);
  } else if (typ == "GSV" && p.size() >= 4) {
    const int ile = atoi(p[1].c_str()), nr = atoi(p[2].c_str());
    const char s = p[0][1];
    if (nr == 1) d.zbierane.clear();
    for (size_t i = 4; i + 3 < p.size() && d.zbierane.size() < 24; i += 4)
      if (!p[i].empty()) d.zbierane.push_back({s, atoi(p[i].c_str()), p[i + 3].empty() ? -1 : atoi(p[i + 3].c_str())});
    if (nr == ile) {  // podmieniamy tylko satelity tego systemu
      auto &v = d.sat;
      v.erase(std::remove_if(v.begin(), v.end(), [s](const Satelita &x) { return x.system == s; }), v.end());
      v.insert(v.end(), d.zbierane.begin(), d.zbierane.end());
      std::stable_sort(v.begin(), v.end(), [](const Satelita &a, const Satelita &b) { return a.sila > b.sila; });
      d.zbierane.clear();
    }
  }
  return true;
}

// Bajty z UART: składa zdania NMEA, a przy okazji poznaje ramki UBX (moduły z dronów bywają w nie przestawione)
struct Skladacz {
  std::string z;
  int u = 0, dl = 0;
  uint8_t a = 0, b = 0;
  // true = przyszło całe dobre zdanie albo ramka
  bool bajt(Dane &d, uint8_t c, uint32_t ms) {
    if (ubx_(c)) return d.ubx++, d.ostatnie = ms, true;
    if (c == '$') { z = "$"; return false; }
    if (z.empty()) return false;
    if (c == '\r' || c == '\n') {
      std::string t;
      t.swap(z);
      return zdanie(d, t, ms);
    }
    if (c < 32 || c > 126 || z.size() > 100) return z.clear(), false;
    z += (char) c;
    return false;
  }
  void od_nowa() { z.clear(), u = 0; }

 private:
  bool ubx_(uint8_t c) {
    switch (u) {
      case 0: u = c == 0xB5; return false;
      case 1: u = c == 0x62 ? 2 : c == 0xB5; a = b = 0; return false;
      case 2: case 3: suma_(c); u++; return false;
      case 4: suma_(c); dl = c; u++; return false;
      case 5: suma_(c); dl |= c << 8; u = dl > 1024 ? 0 : dl ? 6 : 7; return false;
      case 6: suma_(c); if (!--dl) u = 7; return false;
      case 7: u = c == a ? 8 : 0; return false;
      default: u = 0; return c == b;
    }
  }
  void suma_(uint8_t c) { a += c, b += a; }
};

// Szukanie: każdy pin z każdą prędkością przez 1,3 s (moduł mówi raz na sekundę)
static const int PINY[2] = {27, 22};
static const int PREDKOSCI[5] = {9600, 38400, 57600, 115200, 4800};
struct Szukanie {
  int nr = 0;
  bool jest = false;
  uint32_t od = 0, bajtow = 0, obiegow = 0;
  int pin() const { return PINY[nr & 1]; }
  int predkosc() const { return PREDKOSCI[nr / 2]; }
  // true = ustaw UART od nowa
  bool tick(const Dane &d, uint32_t ms, uint32_t dobre_przed) {
    if (d.zdan + d.ubx > dobre_przed) jest = true;
    if (jest) {
      if (ms - d.ostatnie < 6000) return false;
      jest = false;
      od = ms;
      return true;  // zamilkł: najpierw ten sam pin i prędkość
    }
    if (ms - od < 1300) return false;
    od = ms;
    if (++nr == 10) nr = 0, obiegow++;
    return true;
  }
};

// czas polski: ostatnia niedziela marca i października, 1:00 UTC
inline time_t utc(const Dane &d) {
  if (d.sek_dnia < 0 || d.rok < 2020 || d.mies < 1 || d.mies > 12 || d.dzien < 1 || d.dzien > 31) return 0;
  const int r = d.rok - (d.mies <= 2), m = d.mies + (d.mies > 2 ? -3 : 9);
  const long era = r / 400, roe = r - era * 400, doy = (153 * m + 2) / 5 + d.dzien - 1, doe = roe * 365 + roe / 4 - roe / 100 + doy;
  return (time_t) (era * 146097L + doe - 719468L) * 86400 + d.sek_dnia;
}
inline time_t w_polsce(time_t t) {
  struct tm x;
  gmtime_r(&t, &x);
  const int nd = x.tm_mday - x.tm_wday;  // najbliższa miniona niedziela (dzień miesiąca)
  bool lato = x.tm_mon > 2 && x.tm_mon < 9;
  if (x.tm_mon == 2 || x.tm_mon == 9) {
    const bool po = nd >= 25 && !(x.tm_wday == 0 && x.tm_hour < 1);
    lato = x.tm_mon == 2 ? po : !po;
  }
  return t + (lato ? 7200 : 3600);
}

enum Strona { S_DANE, S_SAT, S_SUROWE, S_WYJDZ };
enum Klik { K_NIC, K_STRONA, K_WYJDZ };

struct Ekran {
  Dane d;
  Szukanie sz;
  Strona s = S_DANE;
  std::string wersja, blad;
  uint32_t ms = 0;

  static std::string f(const char *w, double v) {
    if (std::isnan(v)) return "--";
    char b[24];
    snprintf(b, sizeof b, w, v);
    return b;
  }
  static std::string trwa(uint32_t s) {
    char b[16];
    snprintf(b, sizeof b, "%u:%02u", (unsigned) (s / 60), (unsigned) (s % 60));
    return b;
  }
  int slychac() const { return std::count_if(d.sat.begin(), d.sat.end(), [](const Satelita &x) { return x.sila > 0; }); }
  std::string lacze() const { return "IO" + std::to_string(sz.pin()) + ", " + std::to_string(sz.predkosc()); }

  template<typename P> void rysuj(P &p) {
    p.prostokat(0, 0, 320, 240, 0x101418);
    p.prostokat(0, 0, 320, 28, 0x1565C0);
    p.napis(8, 3, true, BIALY, "PRÓBA GPS", false);
    const std::string prawa = sz.jest ? lacze() : "v" + wersja;
    p.napis(312 - p.szerokosc(prawa, false), 6, false, BIALY, prawa, false);
    switch (s) {
      case S_DANE: dane_(p); break;
      case S_SAT: satelity_(p); break;
      case S_SUROWE: surowe_(p); break;
      default: wyjdz_(p); break;
    }
    static const char *const Z[4] = {"Dane", "Satelity", "Surowe", "Wyjdź"};
    for (int i = 0; i < 4; i++) klawisz_(p, 4 + i * 79, 204, 75, 32, Z[i], s == i ? 0x1E88E5 : KARTA);
  }
  Klik dotyk(int x, int y) {
    if (y >= 200) return s = (Strona) std::clamp(x / 80, 0, 3), K_STRONA;
    if (s == S_WYJDZ && y >= 146 && y < 196) {
      if (x < 160) return K_WYJDZ;
      return s = S_DANE, K_STRONA;
    }
    return K_NIC;
  }

 private:
  static const uint32_t BIALY = 0xFFFFFF, SZARY = 0xB0BEC5, KARTA = 0x263238;
  template<typename P> static void klawisz_(P &p, int x, int y, int w, int h, const char *t, uint32_t c) {
    p.prostokat(x, y, w, h, c);
    p.napis(x + w / 2, y + h / 2 - 9, false, BIALY, t, true);
  }
  template<typename P> static void pole_(P &p, int x, int y, const char *nazwa, const std::string &w) {
    p.prostokat(x, y, 154, 42, KARTA);
    p.napis(x + 6, y + 2, false, SZARY, nazwa, false);
    p.napis(x + 6, y + 18, true, BIALY, w, false);
  }
  template<typename P> void stan_(P &p) {
    std::string t;
    uint32_t c = 0xB26A00;
    if (!sz.jest) t = "Szukam modułu: " + lacze(), c = 0xB23A3A;
    else if (!d.zdan) t = "Jest, ale mówi binarnie (UBX)";
    else if (d.pozycja) t = std::string("Jest pozycja ") + (d.tryb == 3 ? "3D" : "2D") + ", po " + trwa(d.fix_po), c = 0x2E7D32;
    else t = "Działa, szuka satelitów " + trwa((ms - d.pierwsze) / 1000);
    p.prostokat(4, 32, 312, 24, c);
    p.napis(160, 35, false, BIALY, t, true);
  }
  template<typename P> void dane_(P &p) {
    stan_(p);
    if (!sz.jest && !d.zdan) {
      static const char *const T[6] = {"Złącze CN1 (3.3V, IO27, IO22, GND):", "VCC modułu do 3.3V, GND do GND,", "TX modułu do IO27.",
                                       "", "Jeśli po pół minuty nic się nie zmienia,", "sprawdź przewody. Zakładka Surowe pomoże."};
      for (int i = 0; i < 6; i++) p.napis(8, 66 + i * 21, false, i ? SZARY : BIALY, T[i], false);
      return;
    }
    const bool poz = d.pozycja && sz.jest;
    pole_(p, 4, 60, "Szerokość", poz ? f("%.5f", d.szer) : "--");
    pole_(p, 162, 60, "Długość", poz ? f("%.5f", d.dlug) : "--");
    pole_(p, 4, 106, "Prędkość", poz && !std::isnan(d.predk) ? f("%.1f km/h", d.predk) : "--");
    pole_(p, 162, 106, "Wysokość", poz && !std::isnan(d.wys) ? f("%.0f m", d.wys) : "--");
    pole_(p, 4, 152, "Satelity użyte / są", std::to_string(d.uzyte) + " / " + std::to_string(slychac()));
    const time_t t = utc(d);
    char b[40] = "--", n[40] = "Czas";
    if (t) {
      const time_t l = w_polsce(t);
      struct tm x;
      gmtime_r(&l, &x);
      snprintf(n, sizeof n, "%02d.%02d.%04d", x.tm_mday, x.tm_mon + 1, x.tm_year + 1900);
      snprintf(b, sizeof b, "%02d:%02d:%02d", x.tm_hour, x.tm_min, x.tm_sec);
    }
    pole_(p, 162, 152, n, b);
  }
  template<typename P> void satelity_(P &p) {
    p.napis(8, 32, false, BIALY, "Widać " + std::to_string(d.sat.size()) + ", słychać " + std::to_string(slychac()) + ", użyte " + std::to_string(d.uzyte) +
                                     ", HDOP " + f("%.1f", d.hdop), false);
    if (d.sat.empty()) {
      p.napis(160, 100, false, SZARY, "Jeszcze żadnego. Moduł musi widzieć niebo,", true);
      p.napis(160, 122, false, SZARY, "w domu połóż go przy samym oknie.", true);
      return;
    }
    const int n = std::min<int>(12, d.sat.size());
    for (int i = 0; i < n; i++) {
      const auto &x = d.sat[i];
      const int h = std::clamp(x.sila, 0, 50) * 2, y = 176 - h, lx = 6 + i * 26;
      p.prostokat(lx, 176 - 100, 22, 100, 0x1B2226);
      p.prostokat(lx, y, 22, h, x.sila >= 30 ? 0x43A047 : x.sila >= 20 ? 0xFB8C00 : 0xE53935);
      if (x.sila > 0) p.napis(lx + 11, y - 18, false, BIALY, std::to_string(x.sila), true);
      p.napis(lx + 11, 179, false, SZARY, std::to_string(x.nr), true);
    }
  }
  template<typename P> void surowe_(P &p) {
    p.napis(8, 32, false, BIALY, lacze() + ": dobre " + std::to_string(d.zdan) + ", złe " + std::to_string(d.zlych) + ", UBX " + std::to_string(d.ubx), false);
    p.napis(8, 51, false, SZARY, "Bajtów: " + std::to_string(sz.bajtow) + (sz.jest ? "" : ", szukam, obieg " + std::to_string(sz.obiegow + 1)), false);
    if (!d.zdan) return p.napis(8, 84, false, SZARY, sz.bajtow ? "Coś słychać, ale to jeszcze nie NMEA." : "Cisza: brak zasilania albo TX nie dochodzi.", false);
    for (int i = 0; i < 6; i++) {
      std::string t = d.surowe[i];
      while (!t.empty() && p.szerokosc(t, false) > 304) t.pop_back();
      p.napis(8, 74 + i * 20, false, 0x80CBC4, t, false);
    }
  }
  template<typename P> void wyjdz_(P &p) {
    static const char *const T[4] = {"Wrócić do zwykłego programu?", "Moduł przejdzie w tryb awaryjny, połączy się", "z Wi-Fi i pobierze najnowszą wersję ze strony.",
                                     "Ustawienia i historia zostają."};
    for (int i = 0; i < 4; i++) p.napis(160, 38 + i * 24, i == 0, i ? SZARY : BIALY, T[i], true);
    if (!blad.empty()) p.napis(160, 130, false, 0xFF8A80, blad, true);
    klawisz_(p, 8, 150, 148, 42, "Tak, wróć", 0x2E7D32);
    klawisz_(p, 164, 150, 148, 42, "Nie", KARTA);
  }
};
}  // namespace gps

#ifdef USE_ESP32
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esphome/core/log.h"
namespace gps {
inline Ekran ekran;
inline Skladacz skladacz;
inline uint32_t dobre_przed = 0;
static const uart_port_t PORT = UART_NUM_2;
inline void ustaw() {  // tylko odbiór: nic nie nadajemy, więc zamienione przewody nie szkodzą
  static int stary = -1;
  const int pin = ekran.sz.pin();
  if (stary >= 0 && stary != pin) gpio_reset_pin((gpio_num_t) stary);
  stary = pin;
  uart_set_baudrate(PORT, ekran.sz.predkosc());
  uart_set_pin(PORT, UART_PIN_NO_CHANGE, pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
  gpio_set_pull_mode((gpio_num_t) pin, GPIO_PULLUP_ONLY);
  uart_flush_input(PORT);
  skladacz.od_nowa();
  dobre_przed = ekran.d.zdan + ekran.d.ubx;
}
inline void start() {
  uart_config_t k = {};
  k.baud_rate = 9600, k.data_bits = UART_DATA_8_BITS, k.parity = UART_PARITY_DISABLE, k.stop_bits = UART_STOP_BITS_1;
  k.flow_ctrl = UART_HW_FLOWCTRL_DISABLE, k.source_clk = UART_SCLK_DEFAULT;
  if (uart_driver_install(PORT, 2048, 0, 0, nullptr, 0) != ESP_OK || uart_param_config(PORT, &k) != ESP_OK) ESP_LOGE("gps", "UART nie ruszyl");
  ekran.sz.od = esphome::millis();
  ustaw();
}
inline void tick() {
  uint8_t b[256];
  int n;
  while ((n = uart_read_bytes(PORT, b, sizeof b, 0)) > 0) {
    ekran.sz.bajtow += n;
    for (int i = 0; i < n; i++) skladacz.bajt(ekran.d, b[i], esphome::millis());
  }
  const bool byl = ekran.sz.jest;
  if (ekran.sz.tick(ekran.d, esphome::millis(), dobre_przed)) ustaw();
  if (byl != ekran.sz.jest) ESP_LOGI("gps", "%s: %s", ekran.sz.jest ? "Jest modul" : "Cisza", ekran.lacze().c_str());
}
}  // namespace gps
#endif
