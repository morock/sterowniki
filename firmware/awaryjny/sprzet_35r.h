// Ekran i dotyk płytki Sunton ESP32-3248S035R (3,5" ST7796 480x320, dotyk rezystancyjny) dla programu awaryjnego.
// Ekran i dotyk są na jednej magistrali SPI (CLK 14, MOSI 13, MISO 12). Obraz 320x240 jest powiększany (powieksz.h).
#pragma once
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esphome/core/hal.h"
#include "plotno.h"
#include "powieksz.h"

namespace kolaj {

class Sprzet35r {
 public:
  bool start(int, int obrot) {
    obrot_ = obrot ? 1 : 0;
    gpio_reset_pin(DC);
    gpio_set_direction(DC, GPIO_MODE_OUTPUT);
    gpio_reset_pin(T_IRQ);
    gpio_set_direction(T_IRQ, GPIO_MODE_INPUT);
    spi_bus_config_t m = {};
    m.mosi_io_num = 13, m.miso_io_num = 12, m.sclk_io_num = 14, m.quadwp_io_num = m.quadhd_io_num = -1;
    m.max_transfer_sz = W * WIERSZE * 2;
    spi_device_interface_config_t u = {};
    u.clock_speed_hz = 40000000, u.spics_io_num = 15, u.queue_size = 1;
    u.flags = SPI_DEVICE_NO_DUMMY;  // z tego ekranu niczego nie czytamy
    spi_device_interface_config_t t = {};
    t.clock_speed_hz = 1000000, t.spics_io_num = -1, t.queue_size = 1;  // CS ręcznie: jeden na cały pomiar
    gpio_reset_pin(T_CS);
    gpio_set_direction(T_CS, GPIO_MODE_OUTPUT);
    gpio_set_level(T_CS, 1);
    if (spi_bus_initialize(SPI2_HOST, &m, SPI_DMA_CH_AUTO) != ESP_OK || spi_bus_add_device(SPI2_HOST, &u, &spi_) != ESP_OK ||
        spi_bus_add_device(SPI2_HOST, &t, &spi_t_) != ESP_OK)
      return false;
    gpio_set_pull_mode(GPIO_NUM_12, GPIO_PULLDOWN_ONLY);  // IO12 wysoki przy starcie = złe napięcie flash
    pas_.p = (uint16_t *) heap_caps_malloc(Plotno::W * Plotno::PAS * 2, MALLOC_CAP_8BIT);
    duzy_ = (uint16_t *) heap_caps_malloc(m.max_transfer_sz, MALLOC_CAP_DMA);
    if (!pas_.p || !duzy_) return false;
    // ta sama sekwencja co w programie głównym (ESPHome, model ST7796); komenda, liczba bajtów, bajty... albo ms, 255
    static const uint8_t INIT[] = {0x01, 0, 120, 255, 0xF0, 1, 0xC3, 0xF0, 1, 0x96, 0xC5, 1, 0x1C, 0xB0, 1, 0x80, 0xB4, 1, 0x01,
                                   0xB6, 3, 0x80, 0x02, 0x3B, 0xB7, 1, 0xC6, 0xF0, 1, 0x69, 0xF0, 1, 0x3C, 0x3A, 1, 0x55,
                                   0x20, 0, 0x11, 0, 120, 255, 0x29, 0, 10, 255};
    for (size_t i = 0; i + 1 < sizeof(INIT);) {
      if (INIT[i + 1] == 255) {
        esphome::delay(INIT[i]);
        i += 2;
      } else {
        komenda_(INIT[i], INIT + i + 2, INIT[i + 1]);
        i += 2 + INIT[i + 1];
      }
    }
    static const uint8_t MADCTL[2] = {0x28, 0xE8};  // 90 i 270 stopni, jak ustawia ESPHome
    komenda_(0x36, &MADCTL[obrot_], 1);
    adc_(0xD0);  // włącza sygnał dotyku (IRQ)
    return jest_ = true;
  }
  template<typename U> void rysuj(U &ui) {
    if (!jest_) return;
    static const uint8_t K[4] = {0, 0, (W - 1) >> 8, (W - 1) & 255};
    static const uint8_t R[4] = {0, 0, (H - 1) >> 8, (H - 1) & 255};
    komenda_(0x2A, K, 4);
    komenda_(0x2B, R, 4);
    komenda_(0x2C, nullptr, 0);
    for (pas_.y0 = 0; pas_.y0 < Plotno::H; pas_.y0 += Plotno::PAS) {
      ui.rysuj(pas_);
      for (int y = 0; y < Plotno::PAS * 4 / 3; y += WIERSZE) {
        for (int i = 0; i < WIERSZE; i++) aw_powieksz(pas_.p, y + i, duzy_ + i * W);
        wyslij_(duzy_, W * WIERSZE * 2);
      }
    }
  }
  // Współrzędne obrazu 320x240. tryb: bit 0 odbicie X, bit 1 odbicie Y, bit 2 zamiana osi (jak w programie głównym)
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
    a = skala_(a, 240, tryb & 1);
    b = skala_(b, 320, tryb & 2);
    if (obrot_) x = 319 - b, y = a;  // 270 stopni
    else x = b, y = 239 - a;         // 90 stopni
    return true;
  }
  const char *opis() const { return "ST7796 480x320"; }

 private:
  static constexpr int W = 480, H = 320, WIERSZE = 16;
  static constexpr gpio_num_t DC = GPIO_NUM_2, T_CS = GPIO_NUM_33, T_IRQ = GPIO_NUM_36;
  spi_device_handle_t spi_ = nullptr, spi_t_ = nullptr;
  Plotno pas_;
  uint16_t *duzy_ = nullptr;
  int obrot_ = 0;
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
  int adc_(uint8_t k) {
    spi_transaction_t t = {};
    t.flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA;
    t.length = 24;
    t.tx_data[0] = k;
    if (spi_device_polling_transmit(spi_t_, &t) != ESP_OK) return 0;
    return (t.rx_data[1] << 8 | t.rx_data[2]) >> 3 & 0xFFF;
  }
  static int srodkowy_(int *a) { return std::max(std::min(a[0], a[1]), std::min(std::max(a[0], a[1]), a[2])); }
  static int skala_(int v, int ile, bool odbij) {
    v = std::max(0, std::min(ile - 1, (v - 200) * ile / 3600));
    return odbij ? ile - 1 - v : v;
  }
};
inline Sprzet35r sprzet;

}  // namespace kolaj
