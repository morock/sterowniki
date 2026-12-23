// Test szybkości ekranu CYD 2,8": ta sama droga co w programie (sprzętowe SPI), różne ustawienia.
// Każda próba: pamięć obrazu zamalowana powoli na odwrót, start ekranu i obraz przez sprzętowe SPI
// (góra biała, dół czarny), a potem powolny odczyt z pamięci ekranu. Wynik w logu, bez patrzenia na ekran.
#pragma once
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "test_ekranu.h"

namespace test {
struct Proba {
  int mhz, tryb;
  bool dlugie;  // pauzy po 120 ms zamiast jak w programie
  bool io27;    // IO27 w stanie wysokim, jak w teście kolorów
};
static const Proba PROBY[] = {{40, 0, false, false}, {20, 0, false, false}, {20, 0, true, false}, {10, 0, false, false},
                              {10, 0, true, false},  {4, 0, false, false},  {4, 0, true, false},  {20, 3, false, false},
                              {20, 0, true, true},   {4, 0, true, true}};
static const int PROB = sizeof(PROBY) / sizeof(PROBY[0]);

class Sprzet {
 public:
  bool start(int mhz, int tryb) {
    spi_bus_config_t b = {};
    b.mosi_io_num = MOSI;
    b.miso_io_num = -1;
    b.sclk_io_num = CLK;
    b.quadwp_io_num = b.quadhd_io_num = -1;
    b.max_transfer_sz = 4092;
    if (spi_bus_initialize(SPI2_HOST, &b, SPI_DMA_CH_AUTO) != ESP_OK) return false;
    spi_device_interface_config_t d = {};
    d.clock_speed_hz = mhz * 1000000;
    d.mode = tryb;
    d.spics_io_num = -1;
    d.queue_size = 1;
    return spi_bus_add_device(SPI2_HOST, &d, &dev_) == ESP_OK;
  }
  void stop() {
    if (dev_) spi_bus_remove_device(dev_);
    spi_bus_free(SPI2_HOST);
    dev_ = nullptr;
  }
  void wyslij(const uint8_t *d, size_t n) {
    spi_transaction_t t = {};
    t.length = n * 8;
    t.tx_buffer = d;
    spi_device_polling_transmit(dev_, &t);
  }
  void komenda(uint8_t c, const uint8_t *d = nullptr, size_t n = 0) {
    uint8_t *b = bufor();
    gpio_set_level(CS, 0);
    gpio_set_level(DC, 0);
    b[0] = c;
    wyslij(b, 1);
    gpio_set_level(DC, 1);
    if (n) memcpy(b, d, n), wyslij(b, n);
    gpio_set_level(CS, 1);
  }
  static uint8_t *bufor() {
    static uint8_t *b = (uint8_t *) heap_caps_malloc(480 * 8, MALLOC_CAP_DMA);
    return b;
  }

 private:
  spi_device_handle_t dev_ = nullptr;
};

inline void pol_na_pol(uint16_t gora, uint16_t dol) {  // powoli, bez sprzętowego SPI
  static const uint8_t K[4] = {0, 0, 0, 239}, W[4] = {0, 0, 1, 63};
  komenda(0x2A, K, 4);
  komenda(0x2B, W, 4);
  komenda(0x2C);
  gpio_set_level(CS, 0);
  for (int y = 0; y < 320; y++) {
    const uint16_t k = y < 160 ? gora : dol;
    for (int x = 0; x < 240; x++) bajt(k >> 8), bajt(k & 255);
    if (y % 16 == 0) esphome::App.feed_wdt();
  }
  gpio_set_level(CS, 1);
}
inline uint32_t piksel(int x, int y) {
  const uint8_t k[4] = {0, (uint8_t) x, 0, (uint8_t) (x + 7)}, w[4] = {(uint8_t) (y >> 8), (uint8_t) y, (uint8_t) (y >> 8), (uint8_t) y};
  komenda(0x2A, k, 4);
  komenda(0x2B, w, 4);
  return czytaj(0x2E);
}

inline void proba() {
  static int nr = 0;
  const Proba &p = PROBY[nr % PROB];
  const uint8_t kolmod = 0x55, zero = 0;
  // stan wyjściowy: ekran działa, a w pamięci jest obraz odwrotny (góra czarna, dół biały)
  gpio_set_level(BL[0], 1);
  gpio_set_level(BL[1], p.io27);
  komenda(0x01);
  esphome::delay(150);
  komenda(0x11);
  esphome::delay(130);
  komenda(0x3A, &kolmod, 1);
  komenda(0x36, &zero, 1);
  pol_na_pol(0x0000, 0xFFFF);
  const uint32_t a0 = piksel(100, 40), a1 = piksel(100, 280);

  Sprzet s;
  const bool ok = s.start(p.mhz, p.tryb);
  if (ok) {
    const uint32_t gotowy = esphome::millis() + 120;
    const uint8_t *t = pogoda::EK_SZABLON[1].init;
    const size_t n = pogoda::EK_SZABLON[1].dlugosc;
    for (size_t i = 0; i + 1 < n;) {
      const uint8_t c = t[i], x = t[i + 1];
      i += 2;
      if (x == 255) {
        const int zost = (int) (gotowy - esphome::millis());
        esphome::delay(p.dlugie ? 120 : c ? c : zost > 0 ? zost : 0);
      } else {
        s.komenda(c, t + i, x);
        i += x;
      }
    }
    static const uint8_t K[4] = {0, 0, 0, 239}, W[4] = {0, 0, 1, 63};
    s.komenda(0x36, &zero, 1);
    s.komenda(0x2A, K, 4);
    s.komenda(0x2B, W, 4);
    s.komenda(0x2C);
    gpio_set_level(CS, 0);
    for (int y = 0; y < 320; y += 8) {
      memset(Sprzet::bufor(), y < 160 ? 0xFF : 0x00, 480 * 8);
      s.wyslij(Sprzet::bufor(), 480 * 8);
    }
    gpio_set_level(CS, 1);
  }
  s.stop();
  // powrót do powolnego sterowania; ekranu nie resetujemy, obraz zostaje do następnej próby
  for (gpio_num_t q : {CS, DC}) gpio_set_level(q, 1);
  for (gpio_num_t q : {CLK, MOSI}) {
    gpio_reset_pin(q);
    gpio_set_direction(q, GPIO_MODE_OUTPUT);
    gpio_set_level(q, 0);
  }
  const uint32_t stan = czytaj(0x0A) >> 24, kol = czytaj(0x0C) >> 24;
  int biale = 0, czarne = 0;
  for (int i = 0; i < 16; i++) {
    const int x = 10 + 14 * i, y = 5 + 9 * i;
    biale += __builtin_popcount(piksel(x, y) & 0x00FFFF00) >= 11;
    czarne += __builtin_popcount(piksel(x, 165 + 9 * i) & 0x00FFFF00) <= 2;
  }
  ESP_LOGI("test", "PROBA %d/%d: %2d MHz, tryb SPI %d, pauzy %s, IO27=%d -> biale %d/16, czarne %d/16, 0A=%02X 0C=%02X%s (przed: %08X %08X)",
           nr % PROB + 1, PROB, p.mhz, p.tryb, p.dlugie ? "dlugie" : "jak w programie", p.io27, biale, czarne, (unsigned) stan,
           (unsigned) kol, ok ? "" : " BLAD SPI", (unsigned) a0, (unsigned) a1);
  nr++;
}
}  // namespace test
