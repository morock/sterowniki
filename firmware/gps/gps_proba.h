// Próba odbiornika GPS (NEO-6M i podobne) na CYD 2,8": odczyt NMEA, wykrywanie pinu i prędkości, ekran.
// Odczyt NMEA jest wspólny z głównym programem (../moduly/gps.h).
#pragma once
#include "gps.h"

namespace gps {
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
  ekran.d.pokaz_surowe = true;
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
