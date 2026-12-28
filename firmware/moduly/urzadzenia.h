// =====================================================================
//  EspTool 2,8" - szukanie podłączonych urządzeń (Ustawienia -> Czujniki -> Szukaj)
//
//  Na przycisk moduł sprawdza wolne piny:
//    - IO22 i IO27 (albo pin z pliku modułu): DHT22, potem DS18B20 (1-Wire),
//    - pary pinów I2C z IO23 / IO19 (linie karty SD, pożyczane na chwilę) i wolnymi pinami czujników:
//      INA219 / INA3221 (bateria), BME280, BMP280, AHT, BH1750, ekspandery i inne - wg adresu.
//  "Zapisz" zapamiętuje wynik: przy starcie moduł nie szuka, tylko korzysta z zapisanego
//  (bez zapisu działa jak dawniej - szuka sam). Przekaźniki, głośnik, przyciski i wejścia kotła
//  nic nie odpowiadają, więc wskazuje się je ręcznie. Skanowanie nigdy nie przełącza wyjść.
//  IO16 / IO17 zajmuje sprzętowe I2C ekspandera wejść kotła - tylko pokazujemy, co tam jest.
// =====================================================================
#pragma once
#include <cstring>
#include <string>
#include "jezyk.h"
#include "bateria.h"
#include "czujnik_bme.h"
#include "ekrany.h"
#include "wejscia.h"

namespace kolaj {

struct UrzUst {
  uint32_t magic;
  uint8_t zapisane;
  uint8_t pin[2];  // 0 = nic, 1 = DHT22, 2 = DS18B20
  uint8_t bat;     // 1 = jest miernik baterii
  uint8_t bat_sda, bat_scl, bat_adres, bat_trzy;
  uint32_t kiedy;
  char opis[200];  // co znaleziono, do pokazania
};

class Urzadzenia {
 public:
  UrzUst u{};      // zapisane
  UrzUst w{};      // ostatnie szukanie (do zapisania)
  bool szukano = false;

  void wczytaj() {
    nvs_handle_t h;
    size_t rozm = sizeof(u);
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "ust", &u, &rozm) == ESP_OK && rozm == sizeof(u) && u.magic == MAGIC;
      nvs_close(h);
    }
    if (!ok) memset(&u, 0, sizeof(u));
    u.opis[sizeof(u.opis) - 1] = 0;
  }
  // przy starcie, po ustawieniu pinów czujników: true = jest zapis (bateria ustawiona wg niego)
  bool zastosuj() {
    if (!u.zapisane) return false;
    for (int p = 0; p < 2; p++)
      pogoda::czujniki.ustal(p, u.pin[p] == 1 ? pogoda::PIN_DHT : u.pin[p] == 2 ? pogoda::PIN_DS : pogoda::PIN_SZUKAM, u.pin[p] == 0);
    if (bateria.adc) return false;  // bateria na ADC nie podlega szukaniu
    bateria.wl = u.bat;
    if (u.bat) {
      bateria.init();
      bateria.ustal(u.bat_sda, u.bat_scl, u.bat_adres, u.bat_trzy);
    }
    return true;
  }
  bool zapisz(time_t teraz) {
    if (!szukano) return false;
    w.magic = MAGIC;
    w.zapisane = 1;
    w.kiedy = (uint32_t) teraz;
    u = w;
    zastosuj();
    return zapisz_();
  }
  void zapomnij() {
    memset(&u, 0, sizeof(u));
    zapisz_();
    pogoda::czujniki.odblokuj();
  }

  // sprawdza wszystko teraz (ok. 0,5 s); wynik w w.opis
  void szukaj() {
    memset(&w, 0, sizeof(w));
    std::string t;
    bool wolny[2] = {false, false};
    for (int p = 0; p < 2; p++) {
      const int io = pogoda::czujniki.io(p);
      if (pogoda::czujniki.gps(p)) {
        t += esphome::str_sprintf("IO%d: GPS\n", io);
        continue;
      }
      if (pogoda::czujniki.zajety(p) && bateria.jest() && (bateria.sda == io || bateria.scl == io)) {
        wolny[p] = false;
        continue;  // tu siedzi miernik baterii - znajdzie go szukanie I2C
      }
      #ifdef Z_BME
      if (bme.na_pinie(io)) continue;  // BMP280 / BME280 - też znajdzie go szukanie I2C
      #endif
      pogoda::czujniki.odblokuj_pin(p);
      const int n = pogoda::czujniki.wykryj(p);
      w.pin[p] = n < 0 ? 1 : n > 0 ? 2 : 0;
      if (n < 0) t += esphome::str_sprintf("IO%d: DHT22 (temperatura i wilgotnosc)\n", io);
      else if (n > 0) t += esphome::str_sprintf("IO%d: DS18B20, sztuk: %d\n", io, n);
      else wolny[p] = true;
    }
    // pary pinów do I2C: linie karty SD i to, co zostało wolne
    int piny[4], ile = 0;
    piny[ile++] = 23;
    piny[ile++] = 19;
    for (int p = 0; p < 2; p++)
      if (!pogoda::czujniki.nasluch(p) && (wolny[p] || (pogoda::czujniki.zajety(p) && bateria.jest()))) piny[ile++] = pogoda::czujniki.io(p);
    #ifdef Z_BME
    for (int p = 0; p < 2; p++) {
      const int io = pogoda::czujniki.io(p);
      if (bme.na_pinie(io) && std::find(piny, piny + ile, io) == piny + ile) piny[ile++] = io;
    }
    #endif
    bool uzyty[40] = {};
    for (int i = 0; i < ile; i++)
      for (int j = 0; j < ile; j++) {
        const int d = piny[i], c = piny[j];
        if (d == c || uzyty[d] || uzyty[c] || (d == 19 && c != 23) || (c == 19 && d != 23)) continue;
        std::string s = skanuj_i2c_(d, c);
        if (s.empty()) continue;
        uzyty[d] = uzyty[c] = true;
        t += esphome::str_sprintf("I2C SDA IO%d, SCL IO%d: ", d, c) + s + "\n";
      }
    for (int p = 0; p < 2; p++)
      if (wolny[p] && !uzyty[pogoda::czujniki.io(p)]) t += esphome::str_sprintf("IO%d: nic\n", pogoda::czujniki.io(p));
    // tylko własny ekspander (moduł z odczytem Kotła dostaje jego adres i stany wejść przez sieć)
    if (wejscia.uruchomione() && wejscia.adres) t += esphome::str_sprintf("IO16/IO17: ekspander wejsc PCF8575 0x%02X\n", (unsigned) wejscia.adres);
    if (!w.bat && !bateria.adc && bateria.jest() && !(uzyty[bateria.sda] && uzyty[bateria.scl])) {
      // miernik działa, ale nie odpowiedział w tej chwili - zostaje
      w.bat = 1, w.bat_sda = bateria.sda, w.bat_scl = bateria.scl, w.bat_adres = bateria.adres, w.bat_trzy = bateria.trzy;
      t += esphome::str_sprintf("I2C SDA IO%d, SCL IO%d: %s (bateria)\n", bateria.sda, bateria.scl, bateria.uklad());
    }
    if (pogoda::sd.ok()) t += TL("Karta SD: jest\n");
    if (!t.empty() && t.back() == '\n') t.pop_back();
    Uklad::ustaw(w.opis, sizeof(w.opis), t);
    szukano = true;
    // od razu korzystamy z tego, co znaleziono (zapis dopiero na przycisk)
    if (w.bat && !bateria.adc && !(bateria.jest() && bateria.adres == w.bat_adres && bateria.sda == w.bat_sda)) {
      if (!bateria.wl) bateria.init();
      bateria.wl = true;
      bateria.ustal(w.bat_sda, w.bat_scl, w.bat_adres, w.bat_trzy);
    }
    koc.log(K_INFO, TL("Szukanie urzadzen: ") + t);
  }

 private:
  static const uint32_t MAGIC = 0x55525A31;  // "URZ1"
  bool zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_blob(h, "ust", &u, sizeof(u)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  }
  // co odpowiada na tej parze pinów; pusty tekst = nic
  std::string skanuj_i2c_(int d, int c) {
    std::string s;
    if (!bateria.adc && bateria.jest() && bateria.sda == d && bateria.scl == c) {  // miernik pracuje - nie ruszamy go
      w.bat = 1, w.bat_sda = d, w.bat_scl = c, w.bat_adres = bateria.adres, w.bat_trzy = bateria.trzy;
      s = std::string(bateria.uklad()) + esphome::str_sprintf(" 0x%02X (bateria)", bateria.adres);
    }
    MiekkieI2C m(d, c);
    for (uint8_t x = 0x08; x < 0x78; x++) {
      if ((w.bat && w.bat_sda == d && x == w.bat_adres) || !m.jest(x)) continue;
      std::string n = rozpoznaj_(m, d, c, x);
      s += (s.empty() ? "" : ", ") + n;
    }
    return s;
  }
  std::string rozpoznaj_(MiekkieI2C &m, int d, int c, uint8_t x) {
    uint16_t a = 0, b = 0;
    if (x >= 0x40 && x <= 0x43 && m.czytaj(x, 0xFE, a) && m.czytaj(x, 0xFF, b) && a == 0x5449 && b == 0x3220) {
      if (!w.bat) w.bat = 1, w.bat_sda = d, w.bat_scl = c, w.bat_adres = x, w.bat_trzy = 1;
      return esphome::str_sprintf("INA3221 0x%02X (bateria)", x);
    }
    if ((x == 0x40 || x == 0x41 || x == 0x44 || x == 0x45) && m.pisz(x, 0, 0x8000) && m.czytaj(x, 0, a) && a == 0x399F) {
      if (!w.bat) w.bat = 1, w.bat_sda = d, w.bat_scl = c, w.bat_adres = x, w.bat_trzy = 0;
      return esphome::str_sprintf("INA219 0x%02X (bateria)", x);
    }
    if ((x == 0x76 || x == 0x77) && m.czytaj(x, 0xD0, a)) {
      const uint8_t id = a >> 8;
      #ifdef Z_BME
      if (id == 0x58 || id == 0x60) {
        const bool ok = bme.przyjmij(m, d, c, x);
        return esphome::str_sprintf("%s 0x%02X", id == 0x60 ? "BME280" : "BMP280", x) + (ok ? TL(" (cisnienie)") : TL(" - drugi, nieuzywany"));
      }
      #endif
      return esphome::str_sprintf("%s 0x%02X", id == 0x60 ? "BME280" : id == 0x58 ? "BMP280" : id == 0x61 ? "BME680" : "BMP/BME?", x) +
             TL(" - jeszcze nieobslugiwany");
    }
    const char *n = x == 0x23             ? TL("ekspander PCF8574/8575 albo BH1750")
                    : x >= 0x20 && x <= 0x27 ? TL("ekspander PCF8574/8575")
                    : x == 0x38            ? TL("AHT10/AHT20 albo PCF8574A")
                    : x >= 0x39 && x <= 0x3B ? TL("ekspander PCF8574A")
                    : x == 0x3C || x == 0x3D ? TL("wyswietlacz OLED")
                    : x == 0x5C              ? TL("BH1750 (swiatlo)")
                    : x == 0x44 || x == 0x45 ? "SHT3x / SHT4x"
                    : x >= 0x48 && x <= 0x4B ? TL("ADS1115 albo LM75")
                    : x == 0x68             ? TL("zegar DS3231 albo MPU6050")
                    : x == 0x57             ? TL("pamiec EEPROM")
                                            : TL("nieznany");
    return esphome::str_sprintf("%s 0x%02X", n, x) + (strcmp(n, TL("nieznany")) ? TL(" - jeszcze nieobslugiwany") : "");
  }
};
inline Urzadzenia urzadzenia;

inline void buduj_urzadzenia(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  const bool z = urzadzenia.u.zapisane;
  if (urzadzenia.szukano) {
    u_opis(l, "Znaleziono teraz:", 0xC8D0D8);
    u_opis(l, urzadzenia.w.opis[0] ? urzadzenia.w.opis : "nic", 0xFFFFFF);
  } else {
    u_opis(l, "Stuknij Szukaj: modul sprawdzi wolne piny (ok. 1 s).", 0xC8D0D8);
  }
  lv_obj_t *r = u_rzad(l, 34);
  lv_obj_set_style_pad_column(r, 6, 0);
  lv_obj_set_size(u_przycisk(r, LV_SYMBOL_REFRESH " Szukaj", akcja_cb, LV_EVENT_CLICKED, A_URZ_SZUKAJ, 0x1E88E5, F12), 96, 30);
  if (urzadzenia.szukano)
    lv_obj_set_size(u_przycisk(r, LV_SYMBOL_SAVE " Zapisz", akcja_cb, LV_EVENT_CLICKED, A_URZ_ZAPISZ, 0x2E7D32, F12), 96, 30);
  if (z) lv_obj_set_size(u_przycisk(r, "Zapomnij", akcja_cb, LV_EVENT_LONG_PRESSED, A_URZ_ZAPOMNIJ, 0xB23A3A, F12), 96, 30);
  if (z) {
    u_opis(l, (TL("Zapisane ") + koc_data(urzadzenia.u.kiedy) + TL(" - przy starcie modul nie szuka:")).c_str(), 0xC8D0D8);
    u_opis(l, urzadzenia.u.opis[0] ? urzadzenia.u.opis : "nic", 0xE0E6EC);
  } else {
    u_opis(l, "Nic nie zapisano: modul szuka czujnikow i baterii sam, przy kazdym starcie.");
  }
  u_opis(l, "Zapisz, gdy wszystko jest podlaczone. Przekazniki, glosnik, przyciski i wejscia kotla nie odpowiadaja - "
            "te ustawia sie recznie. Zapomnij (przytrzymaj) wraca do szukania przy starcie.");
}

}  // namespace kolaj
