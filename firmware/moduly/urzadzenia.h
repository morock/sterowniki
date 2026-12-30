// =====================================================================
//  EspTool 2,8" - szukanie podłączonych urządzeń (Ustawienia -> Czujniki -> Szukaj)
//
//  Na przycisk moduł sprawdza wolne piny:
//    - IO22 i IO27 (albo pin z pliku modułu): DHT22, potem DS18B20 (1-Wire),
//    - pary pinów I2C z IO23 / IO19 (linie karty SD, pożyczane na chwilę) i wolnymi pinami czujników:
//      INA219 / INA3221 (bateria), BME280, BMP280, AHT, BH1750, ekspandery i inne - wg adresu.
//  "Zapisz" zapamiętuje wynik: przy starcie moduł nie szuka, tylko korzysta z zapisanego
//  (bez zapisu działa jak dawniej - szuka sam). Od v0.78 następne szukanie porównuje wynik z zapisanym (lista_urz.h). Przekaźniki, głośnik, przyciski i wejścia kotła
//  nic nie odpowiadają, więc wskazuje się je ręcznie. Skanowanie nigdy nie przełącza wyjść.
//  IO16 / IO17 zajmuje sprzętowe I2C ekspandera wejść kotła - tylko pokazujemy, co tam jest.
// =====================================================================
#pragma once
#include <cstring>
#include <string>
#include "gps_ekran.h"
#include "jezyk.h"
#include "bateria.h"
#include "czujnik_bme.h"
#include "ruch.h"
#include "lcd_i2c.h"
#include "we_i2c.h"
#include "wy_i2c.h"
#include "ekrany.h"
#include "lista_urz.h"
#include "wejscia.h"

namespace kolaj {

struct UrzUst {
  uint32_t magic;
  uint8_t zapisane;
  uint8_t pin[2];  // 0 = nic, 1 = DHT22, 2 = DS18B20
  uint8_t bat;     // 1 = jest miernik baterii
  uint8_t bat_sda, bat_scl, bat_adres, bat_trzy;
  uint32_t kiedy;
  char opis[200];  // dawniej tekst wyniku, od v0.78 pusty (lista w osobnym zapisie); zmiana rozmiaru skasowałaby zapis
};

// v0.92: gniazdo karty SD (piny jak w dziennik.h i plytki/*/przygotuj*.py)
#if defined(PLYTKA7) || defined(PLYTKA35)
#define SD_PINY "CS IO10, SCK IO12, MISO IO13, MOSI IO11"
#elif defined(PLYTKA43)
#define SD_PINY "CS IO42, SCK IO43, MISO IO39, MOSI IO44"
#else
#define SD_PINY "CS IO5, SCK IO18, MISO IO19, MOSI IO23"
#endif
class Urzadzenia {
 public:
  UrzUst u{};      // zapisane, do startu: wynika z listy
  ListaUrz l;      // zapisane i ostatnie szukanie
  bool szukano = false;
  int linie = -1;  // v0.91: gdy nic nie odpowiada na IO27 / IO22: bit 1 = IO27 ma napięcie, bit 0 = IO22

  void wczytaj() {
    nvs_handle_t h;
    size_t rozm = sizeof(u), r2 = sizeof(l.z);
    bool ok = false, lista = false;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "ust", &u, &rozm) == ESP_OK && rozm == sizeof(u) && u.magic == MAGIC;
      lista = nvs_get_blob(h, "lista", &l.z, &r2) == ESP_OK && r2 == sizeof(l.z) && l.z.wersja == 1 && l.z.ile <= ListaUrz::ILE;
      nvs_close(h);
    }
    if (!ok) memset(&u, 0, sizeof(u));
    if (lista) return;
    l.z = {};
    if (!u.zapisane) return;
    // zapis sprzed v0.78: czujniki na złączach i miernik; reszta wyjdzie przy szukaniu jako nowa
    for (int p = 0; p < 2; p++)
      if (u.pin[p]) l.z.w[l.z.ile++] = {(uint8_t) (u.pin[p] == 1 ? U_DHT : U_DS), (uint8_t) pogoda::czujniki.io(p), 0, (uint8_t) (u.pin[p] == 2)};
    if (u.bat) l.z.w[l.z.ile++] = {(uint8_t) (u.bat_trzy ? U_INA3221 : U_INA219), u.bat_sda, u.bat_scl, u.bat_adres};
  }
  // przy starcie, po ustawieniu pinów czujników: true = jest zapis (bateria ustawiona wg niego)
  bool zastosuj() {
    if (!u.zapisane) return false;
    for (int p = 0; p < 2; p++) piny_(p);
    if (bateria.adc) return false;  // bateria na ADC nie podlega szukaniu
    if (u.bat && bateria.wl && bateria.miernik() && bateria.sda == u.bat_sda && bateria.scl == u.bat_scl && bateria.adres == u.bat_adres) return true;  // już mierzy
    bateria.wl = u.bat;
    if (u.bat) {
      bateria.init();
      bateria.ustal(u.bat_sda, u.bat_scl, u.bat_adres, u.bat_trzy);
    }
    return true;
  }
  // pierwszy zapis: wszystko, co znaleziono
  bool zapisz(time_t teraz) {
    if (!szukano) return false;
    l.zapisz_wszystko();
    return zmiana_(teraz);
  }
  bool dodaj(int i, time_t teraz) { return szukano && l.dodaj(i) && zmiana_(teraz); }
  bool usun(int i, time_t teraz) { return l.usun(i) && zmiana_(teraz); }
  void zapomnij() {
    memset(&u, 0, sizeof(u));
    l.z = {};
    zapisz_();
    pogoda::czujniki.odblokuj();
  }

  // sprawdza wszystko teraz (ok. 0,5 s, a gdy działający DHT22 nie zdążył odpowiedzieć, 2 s dłużej); wynik w l.teraz
  void szukaj() {
    w_ = {};
    l.zacznij();
    #ifdef POKAZ_WWW
    // emulator: zmyślone urządzenia; po zapisaniu DHT22 milczy, a dochodzi BMP280
    if (!u.zapisane) l.widze({U_DHT, 22});
    l.widze({U_INA3221, 23, 19, 0x40});
    if (u.zapisane) l.widze({U_BMP280, 23, 19, 0x76});
    #ifdef Z_BME
    l.widze({U_INNE, 27, 22, 0x27});
    #endif
    l.widze({U_SD});
    linie = -1;
    szukano = true;
    return;
    #endif
    #ifdef Z_GPS
    if (jazda.odpowiada() && (jazda.u.pin == Jazda::DIODA || jazda.u.pin == 35)) l.widze({U_GPS, jazda.u.pin});
    #endif
    bool wolny[2] = {false, false};
    for (int p = 0; p < 2; p++) {
      const int io = pogoda::czujniki.io(p);
      if (pogoda::czujniki.gps(p)) {
        l.widze({U_GPS, (uint8_t) io});
        continue;
      }
      if (pogoda::czujniki.zajety(p) && bateria.miernik() && (bateria.sda == io || bateria.scl == io)) {
        wolny[p] = false;
        continue;  // tu siedzi miernik baterii - znajdzie go szukanie I2C
      }
      #ifdef Z_BME
      if (bme.na_pinie(io) || ruch.na_pinie(io) || lcd_zn.na_pinie(io) || wej.na_pinie(io)) continue;  // BMP280 / BME280 - też znajdzie go szukanie I2C
      #endif
      pogoda::czujniki.odblokuj_pin(p);
      const bool dzialal = pogoda::dht_ok[p];
      int n = pogoda::czujniki.wykryj(p);
      if (!n && dzialal) {  // DHT22 odpowiada najwyżej co 2 sekundy
        esphome::delay(2100);
        n = pogoda::czujniki.wykryj(p);
      }
      if (n) l.widze({(uint8_t) (n < 0 ? U_DHT : U_DS), (uint8_t) io, 0, (uint8_t) (n > 0 ? n : 0)});
      else wolny[p] = true;
    }
    // pary pinów do I2C: linie karty SD i to, co zostało wolne
    int piny[4], ile = 0;
    piny[ile++] = 23;
    piny[ile++] = 19;
    for (int p = 0; p < 2; p++)
      if (!pogoda::czujniki.nasluch(p) && (wolny[p] || (pogoda::czujniki.zajety(p) && bateria.miernik()))) piny[ile++] = pogoda::czujniki.io(p);
    #ifdef Z_BME
    for (int p = 0; p < 2; p++) {
      const int io = pogoda::czujniki.io(p);
      if ((bme.na_pinie(io) || ruch.na_pinie(io) || lcd_zn.na_pinie(io) || wej.na_pinie(io)) && std::find(piny, piny + ile, io) == piny + ile) piny[ile++] = io;
    }
    #endif
    bool uzyty[40] = {};
    for (int i = 0; i < ile; i++)
      for (int j = 0; j < ile; j++) {
        const int d = piny[i], c = piny[j];
        if (d == c || uzyty[d] || uzyty[c] || (d == 19 && c != 23) || (c == 19 && d != 23)) continue;
        if (skanuj_i2c_(d, c)) uzyty[d] = uzyty[c] = true;
      }
    #ifdef Z_BME
    linie = uzyty[27] || uzyty[22] || !wolny[0] || !wolny[1] ? -1 : MiekkieI2C::podciaga(27) * 2 + MiekkieI2C::podciaga(22);
    #endif
    // tylko własny ekspander (moduł z odczytem Kotła dostaje jego adres i stany wejść przez sieć)
    if (wejscia.uruchomione() && wejscia.adres) l.widze({U_EKSPANDER, 16, 17, (uint8_t) wejscia.adres});
    if (!w_.bat && bateria.miernik() && !(uzyty[bateria.sda] && uzyty[bateria.scl])) miernik_();  // działa, ale nie odpowiedział w tej chwili - zostaje
    if (pogoda::sd.ok()) l.widze({U_SD});
    szukano = true;
    #ifdef Z_BME
    if (u.zapisane && l.nazwij()) zapisz_();
    #endif
    // od razu korzystamy z tego, co znaleziono (zapis dopiero na przycisk)
    if (w_.bat && !bateria.adc && !(bateria.miernik() && bateria.adres == w_.adres && bateria.sda == w_.sda)) {
      if (!bateria.wl) bateria.init();
      bateria.wl = true;
      bateria.ustal(w_.sda, w_.scl, w_.adres, w_.trzy);
    }
    // zapisany czujnik, który milczy: dalej o niego pytamy, więc po podłączeniu wróci sam
    if (u.zapisane)
      for (int p = 0; p < 2; p++) {
        bool inny = false;
        for (int i = 0; i < l.ile_teraz; i++) inny |= l.nowe(i) && l.teraz[i].na_pinie(pogoda::czujniki.io(p));
        if (!inny) piny_(p);
      }
    std::string t;
    for (int i = 0; i < l.ile_teraz; i++) t += (i ? ", " : "") + nazwa(l.teraz[i]);
    if (u.zapisane && l.ile_brak()) {
      t += TL("; nie odpowiada: ");
      for (int i = 0, n = 0; i < l.z.ile; i++)
        if (l.brak(i)) t += (n++ ? ", " : "") + nazwa(l.z.w[i]);
    }
    koc.log(K_INFO, TL("Szukanie urzadzen: ") + (t.empty() ? std::string(TL("nic")) : t));
  }

  static std::string nazwa(const Urz &x) {
    switch (x.rodzaj) {
      case U_DHT: return "DHT22";
      case U_DS: return x.x > 1 ? esphome::str_sprintf("DS18B20 x %d", (int) x.x) : std::string("DS18B20");
      case U_GPS: return "GPS";
      case U_INA219: return "INA219";
      case U_INA3221: return "INA3221";
      case U_BMP280: return "BMP280";
      case U_BME280: return "BME280";
      case U_BME680: return "BME680";
      #ifdef Z_BME
      case U_BMP180: return "BMP180";
      case U_KOMPAS: return TL("Kompas GY-271");
      case U_MPU: return TL("Zyroskop MPU6050");
      #endif
      case U_EKSPANDER: return "PCF8575";
      case U_SD: return TL("Karta SD");
      default:
        #ifdef Z_BME
        if (lcd_zn.to(x.a, x.b, x.x)) return lcd_zn.nazwa();
        #endif
        return inny_(x.x);
    }
  }
  static std::string gdzie(const Urz &x) {
    if (x.rodzaj == U_SD) return SD_PINY;
    if (!x.b) return esphome::str_sprintf("IO%d", (int) x.a);
    return esphome::str_sprintf("SDA IO%d, SCL IO%d, 0x%02X", (int) x.a, (int) x.b, (unsigned) x.x);
  }
  #ifdef Z_BME
  struct Eks { uint8_t adres, rodzaj; };
  static inline Eks uklad[16] = {};  // ekspandery rozpoznane przy szukaniu (we_lista.h)
  static uint8_t jaki(uint8_t x) {
    for (const auto &u : wej.l.z.uk)
      if (u.rodzaj && u.rodzaj != UW_PIN && u.adres == x) return u.rodzaj;
    for (const auto &u : wyj.l.z.uk)
      if (u.rodzaj && u.adres == x) return u.rodzaj;
    return uklad[x & 15].adres == x ? uklad[x & 15].rodzaj : 0;
  }
  #endif
  // układ znany, ale program jeszcze z niego nie korzysta
  static bool obcy(const Urz &x) {
    #ifdef Z_BME
    if (x.rodzaj == U_INNE && (pcf_adres(x.x) || x.x == 0x5C || x.x == 0x44 || x.x == 0x45 || x.x == 0x68)) return false;  // urz_ekran.h
    #endif
    return x.rodzaj == U_BME680 || x.rodzaj == U_INNE;
  }

 private:
  static const uint32_t MAGIC = 0x55525A31;  // "URZ1"
  bool zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_blob(h, "lista", &l.z, sizeof(l.z)) == ESP_OK && nvs_set_blob(h, "ust", &u, sizeof(u)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  }
  // ustawienia do startu z listy; przy sporze o pin wygrywa wpis dodany później
  bool zmiana_(time_t teraz) {
    memset(&u, 0, sizeof(u));
    u.magic = MAGIC, u.zapisane = 1, u.kiedy = (uint32_t) teraz;
    for (int i = 0; i < l.z.ile; i++) {
      const Urz &x = l.z.w[i];
      for (int p = 0; p < 2; p++)
        if (x.na_pinie(pogoda::czujniki.io(p))) u.pin[p] = x.rodzaj == U_DHT ? 1 : x.rodzaj == U_DS ? 2 : 0;
      if (x.rodzaj == U_INA219 || x.rodzaj == U_INA3221) u.bat = 1, u.bat_sda = x.a, u.bat_scl = x.b, u.bat_adres = x.x, u.bat_trzy = x.rodzaj == U_INA3221;
    }
    zastosuj();
    return zapisz_();
  }
  void piny_(int p) {
    pogoda::czujniki.ustal(p, u.pin[p] == 1 ? pogoda::PIN_DHT : u.pin[p] == 2 ? pogoda::PIN_DS : pogoda::PIN_SZUKAM, u.pin[p] == 0);
  }
  void miernik_() {
    w_ = {true, (uint8_t) bateria.sda, (uint8_t) bateria.scl, (uint8_t) bateria.adres, bateria.trzy};
    l.widze({(uint8_t) (w_.trzy ? U_INA3221 : U_INA219), w_.sda, w_.scl, w_.adres});
  }
  // co odpowiada na tej parze pinów; false = nic
  bool skanuj_i2c_(int d, int c) {
    bool jest = false;
    if (bateria.miernik() && bateria.sda == d && bateria.scl == c) miernik_(), jest = true;  // miernik pracuje - nie ruszamy go
    MiekkieI2C m(d, c);
    for (uint8_t x = 0x08; x < 0x78; x++) {
      if ((w_.bat && w_.sda == d && x == w_.adres) || !m.jest(x)) continue;
      l.widze({rozpoznaj_(m, d, c, x), (uint8_t) d, (uint8_t) c, x});
      jest = true;
    }
    return jest;
  }
  uint8_t rozpoznaj_(MiekkieI2C &m, int d, int c, uint8_t x) {
    #ifdef Z_BME
    if (pcf_adres(x)) return uklad[x & 15] = {x, (uint8_t) WejI2C::poznaj(m, x)}, U_INNE;  // sam odczyt: za ekspanderem mogą być przekaźniki
    #endif
    uint16_t a = 0, b = 0;
    const bool trzy = x >= 0x40 && x <= 0x43 && m.czytaj(x, 0xFE, a) && m.czytaj(x, 0xFF, b) && a == 0x5449 && b == 0x3220;
    if (trzy || ((x == 0x40 || x == 0x41 || x == 0x44 || x == 0x45) && m.pisz(x, 0, 0x8000) && m.czytaj(x, 0, a) && a == 0x399F)) {
      if (!w_.bat) w_ = {true, (uint8_t) d, (uint8_t) c, x, trzy};
      return trzy ? U_INA3221 : U_INA219;
    }
    if (x == 0x76 || x == 0x77) {
      const uint8_t id = m.czytaj(x, 0xD0, a) ? a >> 8 : 0;
      #ifdef Z_BME
      if (id != 0x61 && !bme.przyjmij(m, d, c, x)) bme.zglos(x);
      if (id == 0x55) return U_BMP180;
      if (id == 0x56 || id == 0x57) return U_BMP280;
      #endif
      if (id == 0x58 || id == 0x60 || id == 0x61) return id == 0x60 ? U_BME280 : id == 0x58 ? U_BMP280 : U_BME680;
    }
    #ifdef Z_BME
    if (const int r = ruch.przyjmij(m, d, c, x)) return r == 1 ? U_KOMPAS : U_MPU;
    #endif
    return U_INNE;
  }
  static const char *inny_(uint8_t x) {
    #ifdef Z_BME
    if (const uint8_t r = pcf_adres(x) ? jaki(x) : 0) return r == UW_PCF8574 ? TL("ekspander PCF8574") : r == UW_PCF8575 ? TL("ekspander PCF8575") : TL("ekspander MCP23017");
    #endif
    return x == 0x23             ? TL("ekspander PCF8574/8575 albo BH1750")
           : x >= 0x20 && x <= 0x27 ? TL("ekspander PCF8574/8575")
           : x == 0x38            ? TL("AHT10/AHT20 albo PCF8574A")
           : x >= 0x39 && x <= 0x3B ? TL("ekspander PCF8574A")
           : x == 0x3C || x == 0x3D ? TL("wyswietlacz OLED")
           : x == 0x5C              ? TL("BH1750 (swiatlo)")
           : x == 0x44 || x == 0x45 ? "SHT3x / SHT4x"
           : x >= 0x48 && x <= 0x4B ? TL("ADS1115 albo LM75")
           : x == 0x68             ? TL("zegar DS3231 albo MPU6050")
           : x == 0x57             ? TL("pamiec EEPROM")
                                   : TL("nieznany uklad I2C");
  }
  struct { bool bat; uint8_t sda, scl, adres; bool trzy; } w_{};  // miernik baterii z ostatniego szukania
};
inline Urzadzenia urzadzenia;

// wiersz listy: nazwa, pod nią piny i stan, po prawej klawisz
inline void urz_wiersz_(lv_obj_t *l, const Urz &x, const char *stan, uint32_t kolor, const char *klawisz, int akcja, bool trzymaj, int info) {
  lv_obj_t *r = u_rzad(l, 38, &st_wiersz);
  #ifdef Z_BME
  lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(r, barwa(0x2C3846), LV_STATE_PRESSED);
  lv_obj_add_event_cb(r, akcja_cb, LV_EVENT_CLICKED, (void *) (intptr_t) (A_URZ_INFO0 + info));
  #endif
  std::string t = Urzadzenia::nazwa(x), g = Urzadzenia::gdzie(x);
  if (*stan) g += (g.empty() ? "" : "  ") + std::string(TL(stan));
  lv_obj_t *n = u_napis(r, (t + (g.empty() ? "" : "\n") + g).c_str(), &lv_font_montserrat_12, kolor);
  lv_obj_set_width(n, 10);
  lv_obj_set_flex_grow(n, 1);
  #ifdef Z_BME
  if (!klawisz) u_napis(r, LV_SYMBOL_RIGHT, &lv_font_montserrat_12, 0x8A949E);
  #endif
  if (klawisz)
    lv_obj_set_size(u_przycisk(r, klawisz, akcja_cb, trzymaj ? LV_EVENT_LONG_PRESSED : LV_EVENT_CLICKED, akcja, trzymaj ? 0xB23A3A : 0x2E7D32, &lv_font_montserrat_12), 60, 28);
}
inline void buduj_urzadzenia(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  const ListaUrz &s = urzadzenia.l;
  const bool z = urzadzenia.u.zapisane, sz = urzadzenia.szukano;
  const int nowe = s.ile_nowych(), brak = s.ile_brak();
  if (!sz) u_opis(l, z ? (TL("Zapisane ") + koc_data(urzadzenia.u.kiedy) + TL(". Szukaj sprawdzi, czy wszystko odpowiada.")).c_str()
                       : "Szukam...", 0xC8D0D8);
  else if (!z) u_opis(l, s.ile_teraz ? "Znaleziono teraz:" : "Nic nie znaleziono.", 0xC8D0D8);
  else if (!nowe && !brak) u_opis(l, LV_SYMBOL_OK " Wszystko OK", 0x81C995);
  else u_opis(l, esphome::str_sprintf("Nowe: %d, nie odpowiada: %d", nowe, brak).c_str(), 0xFFD166);
  #ifdef Z_BME
  if (sz && urzadzenia.linie >= 0)
    u_opis(l, urzadzenia.linie == 3   ? "IO27 i IO22: modul ma zasilanie, ale milczy. BMP280: CSB do 3,3 V (nie do masy), potem na chwile odlacz zasilanie."
              : urzadzenia.linie == 2 ? "Napiecie tylko na IO27: sprawdz przewod SCL (IO22)."
              : urzadzenia.linie == 1 ? "Napiecie tylko na IO22: sprawdz przewod SDA (IO27)."
                                      : "IO27 i IO22: brak napiecia z modulu. Nic nie podlaczone, brak 3,3 V albo zimny lut.", 0xFFD166);
  #endif
  if (sz)
    for (int i = 0; i < s.ile_teraz; i++) {
      if (z && !s.nowe(i)) continue;
      urz_wiersz_(l, s.teraz[i], Urzadzenia::obcy(s.teraz[i]) ? "- jeszcze nieobslugiwany" : z ? "- nowe" : "", 0xFFFFFF, z ? "Dodaj" : nullptr, A_URZ_DODAJ0 + i, false, i);
    }
  if (z)
    for (int i = 0; i < s.z.ile; i++) {
      const bool b = sz && s.brak(i);
      std::string st = !b ? (sz ? "- OK" : "") : s.odpowiada(i) ? esphome::str_sprintf("- odpowiada %d", s.odpowiada(i)) : std::string("- nie odpowiada");
      urz_wiersz_(l, s.z.w[i], st.c_str(), b ? 0xFF8A80 : 0xE0E6EC, b ? "Usun" : nullptr, A_URZ_USUN0 + i, true, ListaUrz::ILE + i);
    }
  if (sz && !z && s.ile_teraz) lv_obj_set_size(u_przycisk(u_rzad(l, 34), LV_SYMBOL_SAVE " Zapisz", akcja_cb, LV_EVENT_CLICKED, A_URZ_ZAPISZ, 0x2E7D32, F12), 96, 30);
  if (z) lv_obj_set_size(u_przycisk(u_rzad(l, 34), "Zapomnij", akcja_cb, LV_EVENT_LONG_PRESSED, A_URZ_ZAPOMNIJ, 0xB23A3A, F12), 96, 30);
  u_opis(l, z ? "Usun i Zapomnij: przytrzymaj. To, co milczy, zostaje na liscie, az je usuniesz."
              : "Zapisz, gdy wszystko jest podlaczone. Nastepne szukanie powie, co doszlo, a co milczy.");
}

}  // namespace kolaj
#include "urz_ekran.h"
#include "we_ekran.h"
#include "dht8_ekran.h"
#include "obslugiwane.h"
