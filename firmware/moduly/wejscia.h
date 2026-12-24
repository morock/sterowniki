// =====================================================================
//  Kocioł 2,8" - wejścia podajnika, pompy CO i zasilania pieca
//
//  Wejście może pochodzić z:
//    P00..P07, P10..P17 - ekspander PCF8575 (I2C: SDA IO16, SCL IO17),
//                         adres 0x20..0x27 znajdowany sam,
//    IO16 / IO17        - wprost z płytki, gdy ekspandera nie ma (wtedy I2C
//                         jest wyłączone; zmiana działa po restarcie),
//    IO35               - wprost (złącze P3; potrzebny zewnętrzny rezystor do 3.3V).
//
//  Odczyt działa w osobnym zadaniu co 13 ms, niezależnie od rysowania ekranu,
//  więc krótkie impulsy nie giną. Moduły optoizolacji 230 V AC dają impulsy
//  100 Hz, dlatego "pracuje" = stan aktywny od >= 25 ms i bez przerwy > 150 ms.
// =====================================================================
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include "jezyk.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esphome/components/i2c/i2c_bus.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace kolaj {

enum Rola : uint8_t { R_PODAJNIK = 0, R_POMPA = 1, R_ZASILANIE = 2, ROL = 3 };

// numery wejść - kolejność jak opcje list wyboru w kociol.yaml
static const int WEJ_IO16 = 16, WEJ_IO17 = 17, WEJ_IO35 = 18, WEJ_BRAK = 19;

struct Zdarzenie {
  uint8_t rola;
  bool praca;
  bool licz;  // false = stan zastany przy starcie (nie jest nowym załączeniem)
  uint32_t ms;
};

class Wejscia {
 public:
  std::atomic<uint16_t> maska{0xFFFF};  // stan wejść ekspandera (1 = wysoki)
  std::atomic<uint8_t> adres{0};        // 0 = ekspander nie odpowiada
  // wyjścia przekaźników (rola Rekuperacja): bit 0 = linia w stanie niskim, 1 = wejście / wyłączone
  std::atomic<uint16_t> wyjscia{0xFFFF};
  std::atomic<int> wejscie[ROL] = {{WEJ_BRAK}, {WEJ_BRAK}, {WEJ_BRAK}};
  std::atomic<bool> odwroc[ROL] = {{true}, {true}, {true}};
  std::atomic<bool> praca[ROL] = {{false}, {false}, {false}};  // stan po filtrze

  void start(esphome::i2c::I2CBus *bus) {
    bus_ = bus;
    for (auto &w : wejscie)
      if (w == WEJ_IO16 || w == WEJ_IO17) wprost_ = true;
    if (wprost_) {
      wejscie_gpio_(GPIO_NUM_16, true);
      wejscie_gpio_(GPIO_NUM_17, true);
    }
    wejscie_gpio_(GPIO_NUM_35, false);
    kolejka_ = xQueueCreate(32, sizeof(Zdarzenie));
    if (kolejka_) xTaskCreate(zadanie_, "wejscia", 3072, this, 5, nullptr);
  }

#ifdef BEZ_EKRANU  // KC868-A16: 16 wejść czyta program płytki, tu tylko filtr i zdarzenia
  void start_z_petli() {
    if (!kolejka_) kolejka_ = xQueueCreate(32, sizeof(Zdarzenie));
  }
  void petla(bool ok, uint16_t stan, uint8_t adr, uint32_t ms) {  // co ok. 20 ms; bit 1 = wyłączone
    if (!kolejka_) return;
    if (ok) {
      maska = stan;
      adres = adr;
      bledy_ = 0;
    } else if (++bledy_ >= 50) {
      adres = 0;
    }
    for (int r = 0; r < ROL; r++) rola_(r, ms);
  }
#endif

  bool odbierz(Zdarzenie &z) { return kolejka_ && xQueueReceive(kolejka_, &z, 0) == pdTRUE; }

  bool wprost() const { return wprost_; }
  bool uruchomione() const { return bus_ != nullptr; }
  // czy którakolwiek rola korzysta z ekspandera
  bool potrzebny() const {
    for (auto &w : wejscie)
      if (w < 16) return true;
    return false;
  }
  // stan elektryczny wejścia roli: 1 wysoki, 0 niski, -1 = nie do odczytania
  int stan(int rola) const { return czytaj_(wejscie[rola]); }

  std::string opis() const {
    if (wprost_) return TL("wylaczony (IO16/IO17 wprost)");
    uint8_t a = adres;
    if (a) return esphome::str_sprintf("PCF8575 0x%02X", a);
    // bez ekspandera obie linie trzyma w górze jego rezystor (albo słaby w ESP32)
    return esphome::str_sprintf("brak odpowiedzi (SDA %d, SCL %d)", gpio_get_level(GPIO_NUM_16), gpio_get_level(GPIO_NUM_17));
  }
  // "P0: 11111101  P1: 11111111" (od P00 / P10)
  std::string bity() const {
    if (!adres) return "--";
    std::string t = "P0: ";
    for (int i = 0; i < 16; i++) {
      if (i == 8) t += "  P1: ";
      t += (maska & (1 << i)) ? '1' : '0';
    }
    return t;
  }

 private:
  static void wejscie_gpio_(gpio_num_t p, bool podciagnij) {
    gpio_reset_pin(p);
    gpio_set_direction(p, GPIO_MODE_INPUT);
    gpio_set_pull_mode(p, podciagnij ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
  }

  int czytaj_(int w) const {
    if (w >= 0 && w < 16) return adres ? ((maska >> w) & 1) : -1;
    if ((w == WEJ_IO16 || w == WEJ_IO17) && wprost_) return gpio_get_level(w == WEJ_IO16 ? GPIO_NUM_16 : GPIO_NUM_17);
    if (w == WEJ_IO35) return gpio_get_level(GPIO_NUM_35);
    return -1;
  }

  void ekspander_(uint32_t ms) {
    if (wprost_ || !bus_) return;
    uint8_t b[2];
    const uint16_t cel = wyjscia;
    const uint8_t wy[2] = {(uint8_t) cel, (uint8_t) (cel >> 8)};
    if (adres) {
      // zapis po zmianie, a gdy coś jest załączone - także co sekundę (po zakłóceniu wraca właściwy stan)
      if (cel != zapisane_ || (cel != 0xFFFF && ms - zapis_ms_ >= 1000)) {
        if (bus_->write(adres, wy, 2) == esphome::i2c::ERROR_OK) zapisane_ = cel;
        zapis_ms_ = ms;
      }
      if (bus_->read(adres, b, 2) == esphome::i2c::ERROR_OK) {
        bledy_ = 0;
        maska = b[0] | (b[1] << 8);
      } else if (++bledy_ >= 5) {
        adres = 0;
        szukano_ = ms;
      }
      return;
    }
    if (szukano_ != 0 && ms - szukano_ < 3000) return;
    szukano_ = ms ? ms : 1;
    static const uint8_t ADRESY[8] = {0x21, 0x20, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27};
    for (uint8_t a : ADRESY) {
      esphome::i2c::ErrorCode e = bus_->write(a, wy, 2);  // stan wysoki = linia jest wejściem
      if (e == esphome::i2c::ERROR_OK && bus_->read(a, b, 2) == esphome::i2c::ERROR_OK) {
        bledy_ = 0;
        maska = b[0] | (b[1] << 8);
        zapisane_ = cel;
        adres = a;
        return;
      }
      if (e == esphome::i2c::ERROR_TIMEOUT) return;  // magistrala zablokowana - inne adresy nic nie dadzą
    }
  }

  void rola_(int r, uint32_t ms) {
    Filtr &f = f_[r];
    int w = wejscie[r];
    int s = czytaj_(w);
    if (w != f.wejscie || s < 0) {  // zmiana przypisania albo brak odczytu: zaczynamy od nowa
      if (f.praca) wyslij_(r, false, false, f.ost);
      f = Filtr{};
      f.wejscie = w;
      if (s < 0) return;
    }
    bool akt = (s != 0) != odwroc[r];
    if (!f.znany) {
      f.znany = true;
      f.od = akt ? ms : 0;
      f.ost = ms;
      if (akt) {
        f.praca = true;
        wyslij_(r, true, false, ms);
      }
      return;
    }
    if (akt) {
      if (f.od == 0) f.od = ms ? ms : 1;
      f.ost = ms;
      if (!f.praca && ms - f.od >= 25) {
        f.praca = true;
        wyslij_(r, true, true, f.od);
      }
    } else if (ms - f.ost > 150) {
      f.od = 0;
      if (f.praca) {
        f.praca = false;
        wyslij_(r, false, false, f.ost);
      }
    }
  }

  void wyslij_(int r, bool praca, bool licz, uint32_t ms) {
    this->praca[r] = praca;
    Zdarzenie z{(uint8_t) r, praca, licz, ms};
    xQueueSend(kolejka_, &z, 0);
  }

  static void zadanie_(void *p) {
    auto *t = static_cast<Wejscia *>(p);
    for (;;) {
      uint32_t ms = esphome::millis();
      t->ekspander_(ms);
      for (int r = 0; r < ROL; r++) t->rola_(r, ms);
      vTaskDelay(pdMS_TO_TICKS(13));
    }
  }

  struct Filtr {
    int wejscie = -1;
    bool znany = false, praca = false;
    uint32_t od = 0, ost = 0;
  };
  esphome::i2c::I2CBus *bus_ = nullptr;
  QueueHandle_t kolejka_ = nullptr;
  bool wprost_ = false;
  int bledy_ = 0;
  uint16_t zapisane_ = 0xFFFF;
  uint32_t zapis_ms_ = 0;
  uint32_t szukano_ = 0;
  Filtr f_[ROL];
};
inline Wejscia wejscia;

}  // namespace kolaj
