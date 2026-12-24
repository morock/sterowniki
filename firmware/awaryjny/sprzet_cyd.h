// Ekran, dotyk, dioda i głośnik płytki ESP32-2432S028 (CYD 2,8") dla programu awaryjnego.
#pragma once
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esphome/core/hal.h"
#include "ekran.h"
#include "plotno.h"

namespace kolaj {

class SprzetCyd {
 public:
  bool start(int zapisany_sterownik, int obrot) {
    pogoda::wyswietlacz.rozpoznaj();
    int ostatni = zapisany_sterownik;
    pogoda::wyswietlacz.wybierz(0, ostatni, 1);
    obrot_ = obrot ? 1 : 0;
    gpio_reset_pin(DC);
    gpio_set_direction(DC, GPIO_MODE_OUTPUT);
    spi_bus_config_t m = {};
    m.mosi_io_num = 13, m.sclk_io_num = 14, m.miso_io_num = m.quadwp_io_num = m.quadhd_io_num = -1;
    m.max_transfer_sz = Plotno::W * Plotno::PAS * 2;
    spi_device_interface_config_t u = {};
    u.clock_speed_hz = 40000000, u.spics_io_num = 15, u.queue_size = 1;
    if (spi_bus_initialize(SPI2_HOST, &m, SPI_DMA_CH_AUTO) != ESP_OK || spi_bus_add_device(SPI2_HOST, &u, &spi_) != ESP_OK) return false;
    pas_.p = (uint16_t *) heap_caps_malloc(m.max_transfer_sz, MALLOC_CAP_DMA);
    if (!pas_.p) return false;
    const auto &s = pogoda::wyswietlacz.szablon();
    for (size_t i = 0; i + 1 < s.dlugosc;) {  // komenda, liczba bajtów, bajty... albo ms, 255
      if (s.init[i + 1] == 255) {
        esphome::delay(s.init[i]);
        i += 2;
      } else {
        komenda_(s.init[i], s.init + i + 2, s.init[i + 1]);
        i += 2 + s.init[i + 1];
      }
    }
    komenda_(0x36, &s.madctl[obrot_], 1);
    for (gpio_num_t p : {T_CLK, T_MOSI, T_CS}) gpio_reset_pin(p), gpio_set_direction(p, GPIO_MODE_OUTPUT);
    for (gpio_num_t p : {T_MISO, T_IRQ}) gpio_reset_pin(p), gpio_set_direction(p, GPIO_MODE_INPUT);
    gpio_set_level(T_CS, 1);
    gpio_set_level(T_CLK, 0);
    return jest_ = true;
  }
  template<typename U> void rysuj(U &ui) {
    if (!jest_) return;
    static const uint8_t K[4] = {0, 0, 319 >> 8, 319 & 255};
    for (pas_.y0 = 0; pas_.y0 < Plotno::H; pas_.y0 += Plotno::PAS) {
      ui.rysuj(pas_);
      const int k = pas_.y0 + Plotno::PAS - 1;
      const uint8_t w[4] = {0, (uint8_t) pas_.y0, 0, (uint8_t) k};
      komenda_(0x2A, K, 4);
      komenda_(0x2B, w, 4);
      komenda_(0x2C, nullptr, 0);
      wyslij_(pas_.p, Plotno::W * Plotno::PAS * 2);
    }
  }
  // tryb: bit 0 odbicie X, bit 1 odbicie Y, bit 2 zamiana osi (jak w programie głównym)
  bool dotyk(int tryb, int &x, int &y) {
    if (!jest_ || gpio_get_level(T_IRQ)) return false;
    gpio_set_level(T_CS, 0);
    const int nacisk = adc_(0xB1) + 0xFFF - adc_(0xC1);
    adc_(0xD1);
    int rx[3], ry[3];
    for (int i = 0; i < 3; i++) ry[i] = adc_(0x91), rx[i] = adc_(0xD1);
    adc_(0xD0);
    gpio_set_level(T_CS, 1);
    if (nacisk < 400) return false;
    int a = srodkowy_(rx), b = srodkowy_(ry);
    if (tryb & 4) std::swap(a, b);
    a = skala_(a, 200, 3750, 240, tryb & 1);
    b = skala_(b, 240, 3800, 320, tryb & 2);
    if (obrot_) x = 319 - b, y = a;  // 270 stopni
    else x = b, y = 239 - a;         // 90 stopni
    return true;
  }
  const char *opis() const { return pogoda::EK_TXT[pogoda::wyswietlacz.uzyty()]; }

 private:
  static constexpr gpio_num_t DC = GPIO_NUM_2, T_CLK = GPIO_NUM_25, T_MOSI = GPIO_NUM_32, T_MISO = GPIO_NUM_39, T_CS = GPIO_NUM_33, T_IRQ = GPIO_NUM_36;
  spi_device_handle_t spi_ = nullptr;
  Plotno pas_;
  int obrot_ = 1;
  bool jest_ = false;
  void wyslij_(const void *d, size_t n) {
    spi_transaction_t t = {};
    t.length = n * 8;
    t.tx_buffer = d;
    spi_device_polling_transmit(spi_, &t);
  }
  void komenda_(uint8_t k, const uint8_t *d, size_t n) {  // dane z flash idą przez pamięć DMA
    static DRAM_ATTR uint8_t b[32];
    b[0] = k;
    gpio_set_level(DC, 0);
    wyslij_(b, 1);
    gpio_set_level(DC, 1);
    if (!n) return;
    memcpy(b, d, std::min(n, sizeof(b)));
    wyslij_(b, std::min(n, sizeof(b)));
  }
  static int adc_(uint8_t k) {
    uint32_t w = 0;
    for (int i = 0; i < 24; i++) {
      gpio_set_level(T_MOSI, i < 8 ? k >> (7 - i) & 1 : 0);
      esphome::delayMicroseconds(1);
      gpio_set_level(T_CLK, 1);
      w = w << 1 | gpio_get_level(T_MISO);
      esphome::delayMicroseconds(1);
      gpio_set_level(T_CLK, 0);
    }
    return (w & 0xFFFF) >> 3 & 0xFFF;
  }
  static int srodkowy_(int *a) { return std::max(std::min(a[0], a[1]), std::min(std::max(a[0], a[1]), a[2])); }
  static int skala_(int v, int od, int po, int ile, bool odbij) {
    v = std::max(0, std::min(ile - 1, (v - od) * ile / (po - od)));
    return odbij ? ile - 1 - v : v;
  }
};
inline SprzetCyd sprzet;

}  // namespace kolaj
