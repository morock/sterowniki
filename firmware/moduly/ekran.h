// =====================================================================
//  EspTool Pogodynka - rozpoznawanie sterownika ekranu
//
//  Płytki ESP32-2432S028 wyglądają tak samo, a mają różne ekrany:
//    ST7789   - zwykle 2x USB, fabrycznie pionowy
//    ILI9341  - zwykle 1x USB, fabrycznie pionowy
//    ILI9342  - 2x USB, fabrycznie POZIOMY (na złym sterowniku: zamazany tekst i tęcza)
//  Przy starcie, zanim ruszy SPI ekranu, pytamy sterownik o numer (D3h: 9341 / 9342),
//  a gdy go nie podaje - sprawdzamy układ pamięci obrazu (pionowy / poziomy).
//  Potem wybieramy gotowy szablon: sekwencję startową i MADCTL dla obu położeń ekranu.
//  Kolejność: wybór ręczny -> wykryty -> ostatnio wykryty -> domyślny (substitutions).
//
//  ESPHome dla wszystkich "widzi" ekran pionowy 240x320 obrócony o 90/270 st.,
//  dlatego dotyk działa tak samo na każdej odmianie (tryb 2).
// =====================================================================
#pragma once
#include <cstdint>
#include <string>
#include "jezyk.h"
#include "driver/gpio.h"
#include "soc/gpio_struct.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace pogoda {

enum Sterownik : uint8_t { EK_NIEZNANY = 0, EK_ST7789 = 1, EK_ILI9341 = 2, EK_ILI9342 = 3 };
static const char *const EK_TXT[4] = {"nieznany", "ST7789", "ILI9341", "ILI9342"};

// format jak w ESPHome mipi_spi: komenda, liczba bajtów, bajty...  albo  ms, 255 = pauza
static const uint8_t EK_INIT_ST7789[] = {
    0x01, 0, 10, 255,
    0xB6, 2, 0x0A, 0x82,
    0xB2, 5, 0x0C, 0x0C, 0x00, 0x33, 0x33,
    0xB7, 1, 0x35,
    0xBB, 1, 0x28,
    0xC0, 1, 0x0C,
    0xC2, 2, 0x01, 0xFF,
    0xC3, 1, 0x10,
    0xC4, 1, 0x20,
    0xC6, 1, 0x0F,
    0xD0, 2, 0xA4, 0xA1,
    0xE0, 14, 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x32, 0x44, 0x42, 0x06, 0x0E, 0x12, 0x14, 0x17,
    0xE1, 14, 0xD0, 0x00, 0x02, 0x07, 0x0A, 0x28, 0x31, 0x54, 0x47, 0x0E, 0x1C, 0x17, 0x1B, 0x1E,
    0x3A, 1, 0x55, 0x20, 0, 0, 255, 0x11, 0, 10, 255, 0x29, 0, 10, 255};
static const uint8_t EK_INIT_ILI9341[] = {
    0x01, 0, 10, 255,
    0xEF, 3, 0x03, 0x80, 0x02,
    0xCF, 3, 0x00, 0xC1, 0x30,
    0xED, 4, 0x64, 0x03, 0x12, 0x81,
    0xE8, 3, 0x85, 0x00, 0x78,
    0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
    0xF7, 1, 0x20,
    0xEA, 2, 0x00, 0x00,
    0xC0, 1, 0x23,
    0xC1, 1, 0x10,
    0xC5, 2, 0x3E, 0x28,
    0xC7, 1, 0x86,
    0x37, 1, 0x00,
    0xB1, 2, 0x00, 0x18,
    0xB6, 3, 0x08, 0x82, 0x27,
    0xF2, 1, 0x00,
    0x26, 1, 0x01,
    0xE0, 15, 0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1, 0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00,
    0xE1, 15, 0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1, 0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F,
    0x3A, 1, 0x55, 0x20, 0, 0, 255, 0x11, 0, 10, 255, 0x29, 0, 10, 255};
static const uint8_t EK_INIT_ILI9342[] = {
    0x01, 0, 10, 255,
    0xCB, 5, 0x39, 0x2C, 0x00, 0x34, 0x02,
    0xCF, 3, 0x00, 0xC1, 0x30,
    0xE8, 3, 0x85, 0x00, 0x78,
    0xEA, 2, 0x00, 0x00,
    0xED, 4, 0x64, 0x03, 0x12, 0x81,
    0xF7, 1, 0x20,
    0xC0, 1, 0x23,
    0xC1, 1, 0x10,
    0xC5, 2, 0x3E, 0x28,
    0xC7, 1, 0x86,
    0xB1, 2, 0x00, 0x1B,
    0xB6, 4, 0x0A, 0xA2, 0x27, 0x00,
    0xF2, 1, 0x00,
    0x26, 1, 0x01,
    0xE0, 15, 0x00, 0x0C, 0x11, 0x04, 0x11, 0x08, 0x37, 0x89, 0x4C, 0x06, 0x0C, 0x0A, 0x2E, 0x34, 0x0F,
    0xE1, 15, 0x00, 0x0B, 0x11, 0x05, 0x13, 0x09, 0x33, 0x67, 0x48, 0x07, 0x0E, 0x0B, 0x23, 0x33, 0x0F,
    0x3A, 1, 0x55, 0x20, 0, 0, 255, 0x11, 0, 10, 255, 0x29, 0, 10, 255};

struct SzablonEkranu {
  const uint8_t *init;
  size_t dlugosc;
  uint8_t madctl[2];  // dla orientacji 0 (90 st.) i 1 (270 st.)
};
static const SzablonEkranu EK_SZABLON[4] = {
    {EK_INIT_ST7789, sizeof(EK_INIT_ST7789), {0x68, 0xA8}},
    {EK_INIT_ST7789, sizeof(EK_INIT_ST7789), {0x68, 0xA8}},
    {EK_INIT_ILI9341, sizeof(EK_INIT_ILI9341), {0x28, 0xE8}},
    {EK_INIT_ILI9342, sizeof(EK_INIT_ILI9342), {0x80, 0x40}},
};

class Ekran {
 public:
  // Musi być wywołane PRZED uruchomieniem magistrali SPI (on_boot, priorytet > 1000)
  void rozpoznaj() {
    for (gpio_num_t p : {CLK, MOSI, CS, DC}) {
      gpio_reset_pin(p);
      gpio_set_direction(p, GPIO_MODE_OUTPUT);
    }
    gpio_reset_pin(MISO);
    gpio_set_direction(MISO, GPIO_MODE_INPUT);
    gpio_set_level(CS, 1);
    gpio_set_level(CLK, 0);
    esphome::delay(10);
    // Reset sterownika (01h) i wyjście z uśpienia (11h): po starym programie zostawały w nim
    // ustawienia, przez które ST7789 udawał poziomy ILI9342 (zamazany obraz do restartu).
    komenda_(0x01, nullptr, 0);
    esphome::delay(130);
    komenda_(0x11, nullptr, 0);
    esphome::delay(20);
    czytaj_(0x04);  // pierwszy odczyt po włączeniu bywa przekłamany
    uint64_t d3 = czytaj_(0xD3), id = czytaj_(0x04);
    surowe_ = esphome::str_sprintf("D3=%010llX 04=%010llX", (unsigned long long) d3, (unsigned long long) id);
    if (jest_(d3, 0x9341, 16)) {
      wykryty_ = EK_ILI9341;
    } else if (jest_(d3, 0x9342, 16)) {
      wykryty_ = EK_ILI9342;
    } else {
      // Ekrany pionowe i poziome potrafią podawać TEN SAM numer (04h = 81 81 B3),
      // ale mają inny układ pamięci obrazu: 240 kolumn x 320 wierszy albo 320 x 240.
      // Zapisujemy próbkę w kolumnie 300 i w wierszu 300 - przetrwa tylko ta, która istnieje.
      static const uint8_t KOLMOD = 0x55, ZERO = 0x00;
      komenda_(0x3A, &KOLMOD, 1);
      komenda_(0x36, &ZERO, 1);
      bool kolumna = probka_(300, 10, 240, 320), wiersz = probka_(10, 300, 320, 240);
      surowe_ += esphome::str_sprintf(" kol300=%d wiersz300=%d", kolumna, wiersz);
      if (kolumna && !wiersz) wykryty_ = EK_ILI9342;
      // ST7789 zawsze podaje jakiś numer w 04h; pionowy ekran z samymi zerami potrzebuje ustawień ILI9341
      // (z ustawieniami ST7789 jest biały)
      else if (wiersz && !kolumna) wykryty_ = id ? EK_ST7789 : EK_ILI9341;
    }
    for (gpio_num_t p : {CLK, MOSI, CS, DC, MISO}) gpio_reset_pin(p);
    gpio_set_pull_mode(MISO, GPIO_PULLDOWN_ONLY);  // IO12 wysoki przy starcie = zle napiecie flash
    ESP_LOGI("ekran", "Sterownik ekranu: %s (%s)", EK_TXT[wykryty_], surowe_.c_str());
  }

  // reczny: 0 = automatycznie, 1..3 = Sterownik
  void wybierz(int reczny, int &ostatni, int domyslny) {
    if (reczny > 0 && reczny < 4) { uzyty_ = (Sterownik) reczny; skad_ = "wybrany recznie"; }
    else if (wykryty_ != EK_NIEZNANY) { uzyty_ = wykryty_; skad_ = "wykryty"; }
    else if (ostatni > 0 && ostatni < 4) { uzyty_ = (Sterownik) ostatni; skad_ = "zapamietany"; }
    else { uzyty_ = (Sterownik) (domyslny > 0 && domyslny < 4 ? domyslny : 1); skad_ = "domyslny"; }
    if (wykryty_ != EK_NIEZNANY) ostatni = wykryty_;
  }
  const SzablonEkranu &szablon() const { return EK_SZABLON[uzyty_]; }

  // ESPHome ustawia MADCTL dla ST7789 - po każdej zmianie obrotu wpisujemy właściwy
  template<typename D> void madctl(D *d, int orientacja) {
    gpio_set_level(DC, 0);
    d->enable();
    d->write_byte(0x36);
    d->disable();
    gpio_set_level(DC, 1);
    d->enable();
    d->write_byte(szablon().madctl[orientacja ? 1 : 0]);
    d->disable();
  }

  Sterownik uzyty() const { return uzyty_; }
  Sterownik wykryty() const { return wykryty_; }
  const std::string &surowe() const { return surowe_; }
  std::string opis() const { return std::string(EK_TXT[uzyty_]) + " (" + TL(skad_) + ")"; }

 private:
  static constexpr gpio_num_t CLK = GPIO_NUM_14, MOSI = GPIO_NUM_13, MISO = GPIO_NUM_12, CS = GPIO_NUM_15,
                              DC = GPIO_NUM_2;

  static void bajt_(uint8_t b) {
    for (int i = 7; i >= 0; i--) {
      gpio_set_level(MOSI, (b >> i) & 1);
      esphome::delayMicroseconds(1);
      gpio_set_level(CLK, 1);
      esphome::delayMicroseconds(1);
      gpio_set_level(CLK, 0);
    }
  }
  static void komenda_(uint8_t cmd, const uint8_t *dane, int n) {
    gpio_set_level(CS, 0);
    gpio_set_level(DC, 0);
    bajt_(cmd);
    gpio_set_level(DC, 1);
    for (int i = 0; i < n; i++) bajt_(dane[i]);
    gpio_set_level(CS, 1);
    esphome::delayMicroseconds(5);
  }
  // komenda + 40 bitów odpowiedzi (z zapasem na takty puste)
  static uint64_t czytaj_(uint8_t cmd) {
    gpio_set_level(CS, 0);
    gpio_set_level(DC, 0);
    bajt_(cmd);
    gpio_set_level(DC, 1);
    uint64_t w = 0;
    for (int i = 0; i < 40; i++) {
      esphome::delayMicroseconds(1);
      gpio_set_level(CLK, 1);
      w = (w << 1) | (gpio_get_level(MISO) ? 1 : 0);
      esphome::delayMicroseconds(1);
      gpio_set_level(CLK, 0);
    }
    gpio_set_level(CS, 1);
    esphome::delayMicroseconds(5);
    return w;
  }
  static void okno_(int x1, int y1, int x2, int y2) {
    uint8_t k[4] = {(uint8_t) (x1 >> 8), (uint8_t) x1, (uint8_t) (x2 >> 8), (uint8_t) x2};
    uint8_t w[4] = {(uint8_t) (y1 >> 8), (uint8_t) y1, (uint8_t) (y2 >> 8), (uint8_t) y2};
    komenda_(0x2A, k, 4);
    komenda_(0x2B, w, 4);
  }
  // prostokąt jednym kolorem: czarny albo biały (linia danych stoi, idą same takty zegara)
  static void maluj_(int x, int y, int szer, int wys, bool bialy) {
    okno_(x, y, x + szer - 1, y + wys - 1);
    gpio_set_level(CS, 0);
    gpio_set_level(DC, 0);
    bajt_(0x2C);
    gpio_set_level(DC, 1);
    gpio_set_level(MOSI, bialy ? 1 : 0);
    for (int n = szer * wys * 16; n > 0; n--) {
      GPIO.out_w1ts = 1UL << CLK;
      GPIO.out_w1ts = 1UL << CLK;
      GPIO.out_w1tc = 1UL << CLK;
      GPIO.out_w1tc = 1UL << CLK;
    }
    gpio_set_level(CS, 1);
    esphome::delayMicroseconds(5);
  }
  static uint32_t piksele_(int x, int y) {
    okno_(x, y, x + 7, y);
    return (uint32_t) czytaj_(0x2E);
  }
  // Czy miejsce x,y leży poza obszarem szer x wys: biała próbka musi przetrwać
  // zamalowanie całego tego obszaru na czarno (adres spoza pamięci "zawija się" do środka).
  bool probka_(int x, int y, int szer, int wys) {
    uint32_t t = esphome::millis();
    maluj_(x, y, 8, 1, true);
    uint32_t a = piksele_(x, y);
    maluj_(0, 0, szer, wys, false);
    uint32_t b = piksele_(x, y);
    surowe_ += esphome::str_sprintf(" [%d,%d: %08X %08X %ums]", x, y, (unsigned) a, (unsigned) b,
                                    (unsigned) (esphome::millis() - t));
    return bialy_(a) && bialy_(b);
  }
  // pomijamy 2 najmłodsze bity każdej składowej (ekran ma 6 bitów) i skrajne bity przesunięcia
  static bool bialy_(uint32_t w) { return __builtin_popcount(w & 0x00FFFF00) >= 11; }
  // czy w odpowiedzi jest szukany numer (przy dowolnym przesunięciu bitów)
  static bool jest_(uint64_t w, uint32_t wzor, int bitow) {
    uint64_t maska = (1ULL << bitow) - 1;
    for (int s = 0; s + bitow <= 40; s++)
      if (((w >> s) & maska) == wzor) return true;
    return false;
  }

  Sterownik wykryty_ = EK_NIEZNANY, uzyty_ = EK_ST7789;
  const char *skad_ = "domyslny";
  std::string surowe_;
};
inline Ekran wyswietlacz;

}  // namespace pogoda
