#pragma once

#include <cmath>
#include <cstdint>
#include "esphome/components/dht/dht.h"
#include "esphome/components/gpio/one_wire/gpio_one_wire.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace miernik {

enum TrybPinu : uint8_t { PIN_SZUKAM, PIN_DHT, PIN_DS };

inline bool dht_ok[2] = {false, false};

class Czujniki {
 public:
  static const int ILE_DS = 4;
  static const int CYKLE_BRAK = 12;

  void ustaw(int p, int io, esphome::dht::DHT *d, esphome::gpio::GPIOOneWireBus *b) {
    pin_[p].io = io;
    pin_[p].dht = d;
    pin_[p].bus = b;
  }

  void ustaw_ds(int i, esphome::sensor::Sensor *s) { ds_[i].sensor = s; }

  TrybPinu tryb(int p) const { return pin_[p].tryb; }
  bool ds_wykryty(int i) const { return ds_[i].adres != 0; }

  void krok1() {
    cykl_++;
    for (int p = 0; p < 2; p++) {
      Pin &w = pin_[p];
      w.pomiar = false;
      if (!w.dht || !w.bus) continue;
      if (w.tryb != PIN_DS || w.brak >= CYKLE_BRAK) {
        if (w.po_ds) {
          w.dht->setup();
          w.po_ds = false;
        }
        dht_ok[p] = false;
        w.dht->update();
        if (dht_ok[p]) {
          if (w.tryb == PIN_DS) zwolnij_(p);
          if (w.tryb != PIN_DHT) {
            w.tryb = PIN_DHT;
            ESP_LOGI("czujniki", "IO%d: wykryto DHT22", w.io);
          }
          w.brak = 0;
          continue;
        }
        if (w.brak < 1000) w.brak++;
        if (w.tryb == PIN_DHT && w.brak < CYKLE_BRAK) continue;
        int n = skanuj_(p);
        if (n > 0 && w.tryb != PIN_DS) {
          w.tryb = PIN_DS;
          ESP_LOGI("czujniki", "IO%d: wykryto DS18B20, sztuk: %d", w.io, n);
        }
      } else if (wolne_() && cykl_ % 6 == 0) {
        skanuj_(p);
      }
      if (w.tryb == PIN_DS && w.bus->skip()) {
        w.bus->write8(0x44);
        w.pomiar = true;
      }
    }
  }

  void krok2() {
    bool dobry[2] = {false, false};
    for (int i = 0; i < ILE_DS; i++) {
      Ds &d = ds_[i];
      if (!d.adres || pin_[d.pin].tryb != PIN_DS) continue;
      float t = pin_[d.pin].pomiar ? czytaj_(pin_[d.pin].bus, d.adres) : NAN;
      if (std::isnan(t)) {
        if (d.brak < 1000) d.brak++;
      } else {
        d.brak = 0;
        dobry[d.pin] = true;
      }
      if (d.sensor) d.sensor->publish_state(t);
    }
    for (int p = 0; p < 2; p++) {
      if (pin_[p].tryb != PIN_DS) continue;
      if (dobry[p]) pin_[p].brak = 0;
      else if (pin_[p].brak < 1000) pin_[p].brak++;
    }
  }

 private:
  struct Pin {
    int io = 0;
    esphome::dht::DHT *dht = nullptr;
    esphome::gpio::GPIOOneWireBus *bus = nullptr;
    TrybPinu tryb = PIN_SZUKAM;
    int brak = 0;
    bool po_ds = false, pomiar = false;
  };

  struct Ds {
    uint64_t adres = 0;
    int pin = 0, brak = 0;
    esphome::sensor::Sensor *sensor = nullptr;
  };

  bool wolne_() const {
    for (const auto &d : ds_)
      if (!d.adres || d.brak >= CYKLE_BRAK) return true;
    return false;
  }

  void zwolnij_(int p) {
    for (auto &d : ds_) {
      if (d.adres && d.pin == p) {
        d.adres = 0;
        d.brak = 0;
        if (d.sensor) d.sensor->publish_state(NAN);
      }
    }
  }

  int skanuj_(int p) {
    Pin &w = pin_[p];
    w.bus->setup();
    w.po_ds = true;
    int n = 0;
    for (uint64_t a : w.bus->get_devices()) {
      uint8_t typ = a & 0xFF;
      if (typ != 0x28 && typ != 0x10 && typ != 0x22 && typ != 0x3B && typ != 0x42) continue;
      n++;
      int miejsce = -1;
      for (int i = 0; i < ILE_DS; i++)
        if (ds_[i].adres == a) miejsce = i;
      for (int i = 0; i < ILE_DS && miejsce < 0; i++)
        if (!ds_[i].adres) miejsce = i;
      for (int i = 0; i < ILE_DS && miejsce < 0; i++)
        if (ds_[i].brak >= CYKLE_BRAK) miejsce = i;
      if (miejsce < 0) continue;
      if (ds_[miejsce].adres != a) ds_[miejsce].brak = 0;
      ds_[miejsce].adres = a;
      ds_[miejsce].pin = p;
    }
    return n;
  }

  static float czytaj_(esphome::gpio::GPIOOneWireBus *b, uint64_t adres) {
    if (!b->select(adres)) return NAN;
    b->write8(0xBE);
    uint8_t d[9];
    uint8_t suma = 0;
    for (auto &x : d) {
      x = b->read8();
      suma |= x;
    }
    if (suma == 0 || esphome::crc8(d, 8) != d[8]) return NAN;
    int16_t surowa = (int16_t) ((d[1] << 8) | d[0]);
    if ((adres & 0xFF) == 0x10) return surowa / 2.0f;
    if (surowa == 85 * 16 && d[6] == 0x0C) return NAN;
    return surowa / 16.0f;
  }

  Pin pin_[2];
  Ds ds_[ILE_DS];
  uint32_t cykl_ = 0;
};

inline Czujniki czujniki;

inline void m_czujniki_ustaw(esphome::dht::DHT *d1, esphome::dht::DHT *d2,
                             esphome::gpio::GPIOOneWireBus *b1,
                             esphome::gpio::GPIOOneWireBus *b2,
                             esphome::sensor::Sensor *ds1,
                             esphome::sensor::Sensor *ds2,
                             esphome::sensor::Sensor *ds3,
                             esphome::sensor::Sensor *ds4) {
  czujniki.ustaw(0, 22, d1, b1);
  czujniki.ustaw(1, 27, d2, b2);
  czujniki.ustaw_ds(0, ds1);
  czujniki.ustaw_ds(1, ds2);
  czujniki.ustaw_ds(2, ds3);
  czujniki.ustaw_ds(3, ds4);
}

}  // namespace miernik
