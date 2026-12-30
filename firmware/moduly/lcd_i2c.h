#pragma once
// =====================================================================
//  LCD 20x4 / 16x2 z ekspanderem PCF8574 jako drugi ekran modułu (v0.92), na tych samych przewodach co czujniki I2C.
//  Włącza go tylko użytkownik (Podłączone -> urządzenie): pod tym samym adresem mogą być przekaźniki, a sterowanie
//  wyświetlaczem przestawia wyjścia P0-P7. Miejsce i ustawienia: NVS kolaj_urz / lcd. Treść stron: urz_ekran.h.
//  Uwaga: zasilony z 5 V ciągnie SDA i SCL do 5 V (rezystory na jego płytce), a ESP32 znosi 3,3 V.
// =====================================================================
#ifdef Z_BME
#include "czujnik_bme.h"
#include "lcd_znaki.h"
#include "ruch.h"

namespace kolaj {

class LcdI2C {
 public:
  static const int STRON = 4;
  bool (*tresc)(int strona, std::string *w) = nullptr;  // false = tej strony teraz nie ma
  std::string w[4];                                     // co jest pokazywane (także podgląd na ekranie)
  int teraz = 0;

  bool wl() const { return z_.wl; }
  #ifdef POKAZ_WWW
  bool jest() const { return z_.wl; }
  #else
  bool jest() const { return z_.wl && ok_; }
  #endif
  bool to(int d, int c, uint8_t x) const { return z_.wl && z_.sda == d && z_.scl == c && z_.adres == x; }
  bool na_pinie(int io) const { return z_.wl && (z_.sda == io || z_.scl == io); }
  int sda() const { return z_.sda; }
  bool male() const { return z_.male; }
  bool swiatlo() const { return z_.swiatlo; }
  int strona() const { return z_.strona; }  // 0 = zmieniają się same
  const char *nazwa() const { return z_.male ? "LCD 16x2" : "LCD 20x4"; }

  void start() {
    size_t r = sizeof(z_);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &h) == ESP_OK) {
      if (nvs_get_blob(h, "lcd", &z_, &r) != ESP_OK || r != sizeof(z_) || z_.wersja != 1 || !pcf_adres(z_.adres)) z_ = {};
      nvs_close(h);
    }
    ruch_obok_() = CzujnikBme::obok;
    CzujnikBme::obok = [](int io) { return (ruch_obok_() && ruch_obok_()(io)) || lcd_pin(io); };
    piny_();
  }
  void wlacz(int d, int c, uint8_t x, bool male) {
    if (!pcf_adres(x)) return;
    if (z_.wl && !to(d, c, x)) wylacz();
    z_.wersja = 1, z_.wl = 1, z_.sda = d, z_.scl = c, z_.adres = x, z_.male = male, z_.strona = 0;
    ok_ = false, nast_ = 0, teraz = 0, dol_ = false;
    piny_(), zapisz_();
    koc.log(pogoda::K_OK, esphome::str_sprintf("%s 0x%02X (SDA IO%d, SCL IO%d)", nazwa(), x, d, c));
  }
  void wylacz() {
    if (ok_ && !zajete_()) {
      MiekkieI2C m(z_.sda, z_.scl);
      lcd_.rozkaz(m, 0x01);
    }
    z_.wl = 0, ok_ = false;
    for (int p = 0; p < 2; p++) {
      const int io = pogoda::czujniki.io(p);
      if ((z_.sda == io || z_.scl == io) && !pogoda::czujniki.nasluch(p) && !bateria_(io) && !bme.na_pinie(io) && !ruch.na_pinie(io)) pogoda::czujniki.oddaj(p);
    }
    zapisz_();
  }
  void zmien_swiatlo() { z_.swiatlo = !z_.swiatlo, zmiana_ = true, zapisz_(); }
  void zmien_strone() {
    z_.strona = (z_.strona + 1) % (STRON + 1), dol_ = false, nast_str_ = 0;
    if (z_.strona) teraz = z_.strona - 1;
    zapisz_();
  }

  // co 200 ms; najwyżej jedna linia na raz (ok. 8 ms), żeby nie zatrzymywać dotyku
  void tick(uint32_t ms) {
    if (!z_.wl || ms < 9000) return;
    #ifndef POKAZ_WWW
    if (zajete_()) return void(ok_ = false);
    if (!ok_) {
      if ((int32_t) (ms - nast_) < 0) return;
      nast_ = ms + 10000;
      piny_();
      MiekkieI2C m(z_.sda, z_.scl);
      lcd_.kol = z_.male ? 16 : 20, lcd_.wier = z_.male ? 2 : 4, lcd_.swiatlo = z_.swiatlo;
      if (!m.jest(z_.adres) || !lcd_.start(m, z_.adres)) return;
      ok_ = true, nast_str_ = 0;
      return;
    }
    #endif
    if (ms - tresc_ms_ >= 1000) tresc_ms_ = ms, piny_(), uklad_(ms);
    #ifndef POKAZ_WWW
    MiekkieI2C m(z_.sda, z_.scl);
    if (zmiana_) zmiana_ = false, lcd_.swiatlo = z_.swiatlo, lcd_.podswietl(m);
    for (int i = 0; i < lcd_.wier; i++) {
      const int k = lcd_.linia(m, i, lcd_tekst(w[i + (z_.male && dol_ ? 2 : 0)], lcd_.kol));
      if (k > 0) break;
      if (k < 0) return ok_ = false, nast_ = ms + 3000, void();
    }
    // po zaniku zasilania układ traci ustawienia: raz na sekundę sprawdzamy, czy odpowiada
    if (ms - tresc_ms_ < 100 && !m.jest(z_.adres)) ok_ = false, nast_ = ms + 3000;
    #endif
  }

 private:
  struct Zapis {
    uint8_t wersja = 0, wl = 0, sda = 0, scl = 0, adres = 0, male = 0, swiatlo = 1, strona = 0;
  } z_;
  static bool lcd_pin(int io);
  static bool (*&ruch_obok_())(int) {
    static bool (*f)(int) = nullptr;
    return f;
  }
  static bool bateria_(int io) { return bateria.miernik() && (bateria.sda == io || bateria.scl == io); }
  bool zajete_() const {  // na pinie słucha GPS
    for (int p = 0; p < 2; p++)
      if (na_pinie(pogoda::czujniki.io(p)) && pogoda::czujniki.nasluch(p)) return true;
    return false;
  }
  void piny_() const {  // pin wyświetlacza nie jest wolnym miejscem na DHT22 / DS18B20
    for (int p = 0; p < 2; p++)
      if (na_pinie(pogoda::czujniki.io(p)) && !pogoda::czujniki.zajety(p) && !pogoda::czujniki.nasluch(p)) pogoda::czujniki.zajmij(p);
  }
  void uklad_(uint32_t ms) {
    if (!tresc) return;
    if (!z_.strona && nast_str_ && (int32_t) (ms - nast_str_) >= 0) {
      if (z_.male && !dol_ && !w[2].empty()) dol_ = true;
      else {
        dol_ = false;
        std::string x[4];
        for (int i = 1; i <= STRON; i++)
          if (tresc((teraz + i) % STRON, x)) {
            teraz = (teraz + i) % STRON;
            break;
          }
      }
      nast_str_ = 0;
    }
    if (!nast_str_) nast_str_ = (ms + (z_.male ? 4000 : 7000)) | 1;
    if (z_.strona && z_.male && (int32_t) (ms - nast_str_) >= 0) dol_ = !dol_ && !w[2].empty(), nast_str_ = 0;
    for (auto &t : w) t.clear();
    if (!tresc(teraz, w)) {
      w[0] = TL("Brak danych");
      if (!z_.strona) teraz = 0;
    }
  }
  void zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "lcd", &z_, sizeof(z_)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }
  LcdZnaki<MiekkieI2C> lcd_;
  bool ok_ = false, zmiana_ = false, dol_ = false;
  uint32_t nast_ = 0, nast_str_ = 0, tresc_ms_ = 0;
};
inline LcdI2C lcd_zn;
inline bool LcdI2C::lcd_pin(int io) { return lcd_zn.na_pinie(io); }

}  // namespace kolaj
#endif
