// =====================================================================
//  EspTool Pogodynka - czujniki na złączu CN1 (IO22 i IO27)
//
//  Na każdym z dwóch pinów program sam sprawdza, co jest podłączone:
//    1. najpierw pyta o DHT22,
//    2. gdy DHT nie odpowiada - szuka czujników DS18B20 (1-Wire).
//  Razem obsługiwane są najwyżej 4 czujniki DS (kolejność wg adresów).
//  Rodzaj pinu zmienia się tylko wtedy, gdy naprawdę coś zostało wykryte:
//  chwilowy brak odczytu nie przestawia ekranu.
//
//  Indeksy czujników w całym programie: 0, 1 = DHT (IO22, IO27), 2..5 = DS1..DS4.
// =====================================================================
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include "esphome/components/dht/dht.h"
#include "esphome/components/gpio/one_wire/gpio_one_wire.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/core/helpers.h"
#include "dziennik.h"
#include "pogoda.h"

namespace pogoda {

inline bool io35_gps = false;  // v0.90: IO35 (złącze P3) zajmuje GPS, nie licznik ani CAN

enum TrybPinu : uint8_t { PIN_SZUKAM, PIN_DHT, PIN_DS };

// ustawiane w filtrze temperatury DHT: czy ostatni odczyt się udał
inline bool dht_ok[2] = {false, false};

class Czujniki {
 public:
  static const int ILE_DS = CZUJNIKI - DS_PIERWSZY;
  static const int CYKLE_BRAK = 12;  // po tylu nieudanych cyklach (co 10 s) szukamy od nowa

  void ustaw(int p, int io, esphome::dht::DHT *d, esphome::gpio::GPIOOneWireBus *b) {
    pin_[p].io = io;
    pin_[p].dht = d;
    pin_[p].bus = b;
  }
  void ustaw_ds(int i, esphome::sensor::Sensor *s) { ds_[i].sensor = s; }

  TrybPinu tryb(int p) const { return pin_[p].tryb; }
  int io(int p) const { return pin_[p].io; }
  bool jest_ds() const { return pin_[0].tryb == PIN_DS || pin_[1].tryb == PIN_DS; }
  // który DHT pokazać na lewym kafelku (gdy DS są na IO22, to DHT z IO27)
  int lewy() const {
    if (bme >= 0 && jest_ds() && pin_[1 - bme].tryb != PIN_DHT) return bme;
    return pin_[0].tryb == PIN_DS && pin_[1].tryb != PIN_DS ? 1 : 0;
  }
  bool ds_wykryty(int i) const { return ds_[i].adres != 0; }
  int ds_pin(int i) const { return ds_[i].pin; }
  // czy dany czujnik (0..5) jest używany - do dziennika, CSV i diody
  bool uzywany(int s) const { return s < DS_PIERWSZY ? pin_[s].tryb != PIN_DS || s == bme : ds_wykryty(s - DS_PIERWSZY); }

  // pin oddany innemu układowi (np. INA219) - przestajemy na nim szukać czujników
  void zajmij(int p) {
    pin_[p].zajety = true;
    pin_[p].tryb = PIN_SZUKAM;
    dht_ok[p] = false;
  }
  bool zajety(int p) const { return pin_[p].zajety; }
  void oddaj(int p) { pin_[p].zajety = false, pin_[p].po_ds = true; }
  int bme = -1;  // v0.77: miejsce (0 albo 1) z temperaturą z BMP280 / BME280, czujnik_bme.h; -1 = nie ma
  // v0.74: na pinie nadaje moduł GPS - niczego tam nie szukamy ani nie wysyłamy
  void zajmij_gps(int p) { zajmij(p), pin_[p].gps = true; }
  void oddaj_gps(int p) { pin_[p].gps = pin_[p].zajety = false, pin_[p].po_ds = true, odblokuj_pin(p); }
  bool gps(int p) const { return pin_[p].gps; }
  bool nasluch(int p) const { return pin_[p].gps || pin_[p].sluch; }  // UART trzyma pin
  // GPS słucha przez chwilę wolnego pinu (gps_ekran.h): w tym czasie bez pytania o DHT i DS
  void sluchaj(int p, bool tak) {
    pin_[p].sluch = tak;
    if (!tak) pin_[p].po_ds = true;
  }
  // v0.13.18: rodzaj pinu zapisany przez użytkownika (szukanie urządzeń) - bez szukania; nic = pin pomijany
  void ustal(int p, TrybPinu t, bool nic) {
    pin_[p].staly = true;
    pin_[p].nic = nic;
    pin_[p].tryb = t;
    if (nic) dht_ok[p] = false;
  }
  bool staly(int p) const { return pin_[p].staly; }
  void odblokuj_pin(int p) { pin_[p].staly = pin_[p].nic = false; }
  void odblokuj() {
    for (int p = 0; p < 2; p++) odblokuj_pin(p);
  }
  // sprawdza pin od razu: -1 = DHT22, n > 0 = tyle DS18B20, 0 = nic
  int wykryj(int p) {
    Pin &w = pin_[p];
    if (w.zajety || w.sluch || !w.dht) return 0;
    if (w.po_ds) {
      w.dht->setup();
      w.po_ds = false;
    }
    dht_ok[p] = false;
    w.dht->update();
    if (dht_ok[p]) {
      if (w.tryb == PIN_DS) zwolnij_(p);
      w.tryb = PIN_DHT;
      w.brak = 0;
      return -1;
    }
    const int n = skanuj_(p);
    if (n > 0) {
      w.tryb = PIN_DS;
      w.brak = 0;
    } else if (w.tryb == PIN_DHT) {
      w.tryb = PIN_SZUKAM;
    }
    return n;
  }
  // szukanie od nowa na żądanie: przy najbliższym odczycie oba piny są sprawdzane od początku
  void szukaj() {
    for (auto &w : pin_)
      if (w.tryb == PIN_DS) w.brak = CYKLE_BRAK;
  }
  // Krok 1 (co 10 s): odczyt DHT, wykrywanie, start pomiaru w DS
  void krok1(time_t teraz) {
    if (!pin_[0].dht || !pin_[1].dht) return;
    cykl_++;
    for (int p = 0; p < 2; p++) {
      Pin &w = pin_[p];
      w.pomiar = false;
      if (w.zajety || w.nic || w.sluch) continue;
      if (w.staly && w.tryb == PIN_DHT) {  // zapisany DHT: tylko odczyt, bez szukania DS
        if (w.po_ds) {
          w.dht->setup();
          w.po_ds = false;
        }
        dht_ok[p] = false;
        w.dht->update();
        continue;
      }
      if (!w.staly && (w.tryb != PIN_DS || w.brak >= CYKLE_BRAK)) {
        if (w.po_ds) {  // 1-Wire zostawia pin w innym trybie niż potrzebuje DHT
          w.dht->setup();
          w.po_ds = false;
        }
        dht_ok[p] = false;
        w.dht->update();
        if (dht_ok[p]) {
          if (w.tryb == PIN_DS) zwolnij_(p);
          if (w.tryb != PIN_DHT) {
            w.tryb = PIN_DHT;
            loguj(K_OK, esphome::str_sprintf("IO%d: wykryto DHT22", w.io), teraz);
          }
          w.brak = 0;
          continue;
        }
        if (w.brak < 1000) w.brak++;
        if (w.tryb == PIN_DHT && w.brak < CYKLE_BRAK) continue;
        int n = skanuj_(p);
        if (n > 0 && w.tryb != PIN_DS) {
          w.tryb = PIN_DS;
          loguj(K_OK, esphome::str_sprintf("IO%d: wykryto DS18B20, sztuk: %d", w.io, n), teraz);
        }
      } else if (wolne_() && cykl_ % 6 == 0) {
        skanuj_(p);  // dołożony czujnik DS wykrywamy bez restartu
      }
      if (w.tryb == PIN_DS && w.bus->skip()) {
        w.bus->write8(0x44);  // start pomiaru we wszystkich DS na tym pinie
        w.pomiar = true;
      }
    }
  }

  // Krok 2 (0,8 s później): odczyt wyników z DS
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
    bool po_ds = false, pomiar = false, zajety = false, staly = false, nic = false, gps = false, sluch = false;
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
    for (auto &d : ds_)
      if (d.adres && d.pin == p) {
        d.adres = 0;
        d.brak = 0;
        if (d.sensor) d.sensor->publish_state(NAN);
      }
  }

  // Szuka DS na pinie; znane czujniki zostają na swoich miejscach, nowe
  // dostają wolne miejsce albo miejsce czujnika, który od dawna milczy.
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
      if (miejsce < 0) continue;  // więcej niż 4 czujniki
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
    if ((adres & 0xFF) == 0x10) return surowa / 2.0f;  // DS18S20
    if (surowa == 85 * 16 && d[6] == 0x0C) return NAN;  // 85° = czujnik dopiero włączony
    return surowa / 16.0f;
  }

  Pin pin_[2];
  Ds ds_[ILE_DS];
  uint32_t cykl_ = 0;
};
inline Czujniki czujniki;

}  // namespace pogoda
