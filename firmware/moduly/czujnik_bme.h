#pragma once
// =====================================================================
//  BMP280 / BME280 / BMP180 podłączony przez I2C (v0.77): moduł znajduje go sam i zapamiętuje miejsce.
//  v0.88: na tych samych przewodach może być drugi (adresy 0x76 i 0x77): pokazujemy oba, do wykresu i Home Assistanta
//  idzie główny; gdy główny zamilknie, zastępuje go drugi.
//  Szuka na tych samych pinach co szukanie urządzeń: IO23 / IO19 (razem z kartą SD i miernikiem baterii)
//  oraz IO27 / IO22, gdy nie ma tam innego czujnika, w obu kolejnościach przewodów.
//  Temperatura i wilgotność zajmują wolne miejsce po DHT22 (czujnik 0 albo 1), więc nazwa, korekta, historia
//  i Home Assistant działają tak samo; ciśnienie ma własny odczyt i wykres (po 10 minut, 30 dni).
//  Tylko z Z_BME (bme.yaml): płytki 2,8" z programem awaryjnym.
// =====================================================================
#ifdef Z_BME
#include <algorithm>
#include <cmath>
#include "bateria.h"
#include "bme280.h"
#include "czujniki.h"
#include "miekkie_i2c.h"
#include "trwaly.h"

namespace kolaj {

class CzujnikBme {
 public:
  static const uint32_t CO_ILE = 30000;
  static const int DO_ZGUBIENIA = 10;  // tyle nieudanych odczytów z rzędu (5 min) i szuka od nowa
  BmeOdczyt o;
  WykDni w{"bme", true};  // a = hPa x 10, b = 1
  void (*podaj)(int miejsce, float t, float h) = nullptr;
  void (*podaj_cis)(float hpa) = nullptr;

  bool wykryty() const { return z_.adres != 0 && jest_; }
  bool jest() const { return wykryty() && !std::isnan(o.hpa); }
  int miejsce() const { return wykryty() ? pogoda::czujniki.bme : -1; }
  const char *uklad() const { return czip_.nazwa(); }
  int sda() const { return z_.sda; }
  uint8_t adres() const { return z_.adres; }
  int scl() const { return z_.scl; }
  bool na_pinie(int io) const { return wykryty() && (z_.sda == io || z_.scl == io); }
  static bool wolny(int io) { return wolny_(io); }
  static inline bool (*obok)(int io) = nullptr;  // pin używany też przez kompas albo żyroskop (ruch.h)
  // drugi czujnik ciśnienia
  BmeOdczyt o2;
  bool drugi() const { return wykryty() && jest2_; }
  const char *uklad2() const { return czip2_.nazwa(); }
  void zamien() {  // drugi zostaje głównym
    if (!drugi()) return;
    std::swap(czip_, czip2_), std::swap(o, o2);
    z_.adres ^= 1, bledy_ = bledy2_ = 0, mierzy_ = false, nast_ = 0, suma_ = 0, ile_ = 0, zmiana_ = NAN;
    zapisz_();
    koc.log(pogoda::K_OK, std::string(TL("Glowny czujnik cisnienia: ")) + uklad());
  }
  float zmiana3h() const { return zmiana_; }  // hPa, NAN = jeszcze nie wiadomo

  void start();
  void start_() {
    size_t r = sizeof(z_);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "bme", &z_, &r) != ESP_OK || r != sizeof(z_) || z_.wersja != 1) z_ = {};
    nvs_close(h);
    byl_ = z_.adres != 0;
  }
  // co sekundę
  void tick(time_t teraz, bool czas_ok, uint32_t ms) {
    if (czas_ok) w.ustal(teraz, ms);
    #ifdef POKAZ_WWW
    return;
    #endif
    if (!jest_) {
      if (ms < 6000 || (int32_t) (ms - nast_) < 0) return;
      nast_ = ms + CO_ILE;
      szukaj_();
      return;
    }
    if (zabrany_()) return zgub_("pin zajal GPS");
    if (mierzy_) {
      mierzy_ = false;
      BmeOdczyt x;
      MiekkieI2C m(z_.sda, z_.scl);
      if (jest2_) {
        BmeOdczyt y;
        if (czip2_.odczytaj(m, y) && dobry_(y)) o2 = y, bledy2_ = 0;
        else if (++bledy2_ >= 3) o2 = {}, jest2_ = bledy2_ < DO_ZGUBIENIA && czip2_.start(m, z_.adres ^ 1);
      } else {
        drugi_(m);
      }
      if (!czip_.odczytaj(m, x) || !dobry_(x)) return blad_(m);
      bledy_ = 0;
      o = x;
      suma_ += x.hpa, ile_++;
      if (podaj_cis) podaj_cis(x.hpa);
      const int s = wybierz_(ms);
      if (s >= 0 && podaj) podaj(s, x.temp, x.wilg);
      return punkt_(teraz, ms);
    }
    if ((int32_t) (ms - nast_) < 0) return;
    nast_ = ms + CO_ILE;
    MiekkieI2C m(z_.sda, z_.scl);
    if (jest2_) czip2_.mierz(m);
    if (czip_.mierz(m)) mierzy_ = true;
    else blad_(m);
  }
  // układ odpowiedział na tych pinach (także z ekranu Szukaj); m = otwarta magistrala na d, c
  // v0.89: dlaczego uklad pod tym adresem nie zostal przyjety
  const char *powod(uint8_t adres) const { return jest_ && adres == (z_.adres ^ 1) ? czip2_.powod : czip_.powod; }
  void zglos(uint8_t x) {  // wpis do dziennika, tylko gdy powód się zmienił
    static const char *bylo[2] = {};
    const char *&b = bylo[x & 1];
    if (!powod(x) || b == powod(x)) return;
    b = powod(x);
    koc.log(pogoda::K_UWAGA, esphome::str_sprintf("0x%02X (id 0x%02X): ", x, czip_.id) + TL(b));
  }
  bool przyjmij(MiekkieI2C &m, int d, int c, uint8_t adres) {
    const bool to = z_.sda == d && z_.scl == c && z_.adres == adres;
    if (jest_ && z_.sda == d && z_.scl == c && adres == (z_.adres ^ 1)) return jest2_ || drugi_(m);
    if (jest_ && (to || !bledy_)) return to;
    if (jest_) zgub_("przelozony na inne piny");
    if (!czip_.start(m, adres)) return false;
    const bool nowe = z_.sda != d || z_.scl != c || z_.adres != adres;
    z_.sda = d, z_.scl = c, z_.adres = adres, z_.wersja = 1;
    jest_ = true, jest2_ = mierzy_ = false, bledy_ = 0, nast_ = 0, o = o2 = {};
    for (int p = 0; p < 2; p++)
      if (moj_(p)) pogoda::czujniki.zajmij(p);
    if (byl_) pogoda::czujniki.bme = z_.miejsce;
    if (nowe) zapisz_();
    koc.log(pogoda::K_OK, esphome::str_sprintf("%s 0x%02X (SDA IO%d, SCL IO%d)", uklad(), adres, d, c));
    return true;
  }

  #ifdef POKAZ_WWW
  // emulator: zmyślone odczyty i tydzień wykresu dla narzedzia/pokaz_www
  void udawaj(time_t teraz, float t, float hpa, float wilg) {
    if (w.znany() && ile_ == 0) {
      ile_ = 1;
      for (int i = 0; i < 1000; i++) w.dodaj((int16_t) ((hpa + 6 * sinf((999 - i) / 140.0f) + 2.5f * sinf((999 - i) / 31.0f)) * 10), 1, teraz - (999 - i) * 600, 0);
      zmiana_ = -1.6f;
    }
    z_ = {1, 27, 22, 0x76, 0, {}};
    jest_ = czip_.bme = true;
    pogoda::czujniki.bme = 0;
    pogoda::czujniki.zajmij(0), pogoda::czujniki.zajmij(1);
    o.temp = t, o.hpa = hpa, o.wilg = wilg;
    jest2_ = czip2_.stary = true, o2.temp = t - 0.3f, o2.hpa = hpa + 0.7f;
  }
  #endif

 private:
  static bool dobry_(const BmeOdczyt &x) { return x.temp > -45 && x.temp < 90 && x.hpa > 300 && x.hpa < 1150; }
  bool drugi_(MiekkieI2C &m) {
    const uint8_t x = z_.adres ^ 1;
    if (!m.jest(x) || !czip2_.start(m, x)) return false;
    jest2_ = true, bledy2_ = 0, o2 = {};
    koc.log(pogoda::K_OK, esphome::str_sprintf("%s 0x%02X ", uklad2(), x) + TL("jako drugi"));
    return true;
  }
  struct Zapis {
    uint8_t wersja, sda, scl, adres;
    int8_t miejsce;
    uint8_t zapas[3];
  };
  bool moj_io_(int io) const { return z_.sda == io || z_.scl == io; }
  // pin złącza czujników używany tylko przez ten układ (miernik baterii na tej samej parze zostaje właścicielem)
  bool moj_(int p) const {
    const int io = pogoda::czujniki.io(p);
    return (z_.sda == io || z_.scl == io) && !(bateria.miernik() && (bateria.sda == io || bateria.scl == io));
  }
  bool zabrany_() const {
    for (int p = 0; p < 2; p++)
      if (moj_(p) && pogoda::czujniki.nasluch(p)) return true;
    return false;
  }
  // pin złącza czujników wolny do sprawdzenia; piny karty SD zawsze
  static bool wolny_(int io) {
    if (bateria.miernik() && (bateria.sda == io || bateria.scl == io)) return true;
    if (obok && obok(io)) return true;
    for (int p = 0; p < 2; p++)
      if (pogoda::czujniki.io(p) == io)
        return !pogoda::czujniki.nasluch(p) && !pogoda::czujniki.zajety(p) && pogoda::czujniki.tryb(p) == pogoda::PIN_SZUKAM;
    return io == 23 || io == 19;
  }
  bool sprawdz_(int d, int c, uint8_t adres) {
    if (d == c || !wolny_(d) || !wolny_(c)) return false;
    MiekkieI2C m(d, c);
    for (uint8_t x : {(uint8_t) 0x76, (uint8_t) 0x77})
      if ((!adres || adres == x) && m.jest(x)) {
        if (przyjmij(m, d, c, x)) return true;
        zglos(x);
      }
    return false;
  }
  void szukaj_() {
    if (z_.adres && sprawdz_(z_.sda, z_.scl, z_.adres)) return;
    const int a = pogoda::czujniki.io(0), b = pogoda::czujniki.io(1);
    if (bateria.miernik() && sprawdz_(bateria.sda, bateria.scl, 0)) return;
    if (sprawdz_(23, 19, 0) || sprawdz_(19, 23, 0) || sprawdz_(b, a, 0) || sprawdz_(a, b, 0)) return;
  }
  // miejsce na temperaturę: czujnik 0 albo 1, na którym nie ma DHT22; -1 = oba zajęte, zostaje samo ciśnienie
  int wybierz_(uint32_t ms) {
    int &s = pogoda::czujniki.bme;
    auto wolne = [](int p) { return pogoda::czujniki.tryb(p) != pogoda::PIN_DHT; };
    if (s < 0 && ms < 30000) return -1;  // po starcie najpierw DHT22 dostaje swoje miejsce
    if (s < 0 || !wolne(s)) s = wolne(0) ? 0 : wolne(1) ? 1 : -1;
    if (s != z_.miejsce || !byl_) z_.miejsce = s, zapisz_();
    return s;
  }
  void blad_(MiekkieI2C &m) {
    if (bledy_ >= 2 && jest2_ && !std::isnan(o2.hpa)) return zamien();
    if (++bledy_ >= DO_ZGUBIENIA) return zgub_("brak odpowiedzi");
    if (bledy_ >= 3) o = {};
    czip_.start(m, z_.adres);  // po chwilowym zaniku zasilania układ trzeba przygotować od nowa
  }
  void zgub_(const char *czemu) {
    for (int p = 0; p < 2; p++)
      if (moj_(p) && !pogoda::czujniki.gps(p) && !(obok && obok(pogoda::czujniki.io(p)))) pogoda::czujniki.oddaj(p);
    jest_ = jest2_ = mierzy_ = false, o2 = {};
    pogoda::czujniki.bme = -1;
    o = {};
    if (podaj_cis) podaj_cis(NAN);
    koc.log(pogoda::K_UWAGA, std::string(uklad()) + ": " + TL(czemu));
  }
  void punkt_(time_t teraz, uint32_t ms) {
    if (punkt_ms_ ? ms - punkt_ms_ < 600000 : ms < 45000) return;
    punkt_ms_ = ms | 1;
    w.dodaj((int16_t) lroundf(suma_ / ile_ * 10), 1, teraz, ms);
    suma_ = 0, ile_ = 0;
    int16_t a[19];
    uint8_t b[19];
    w.widok(19, 1, a, b);
    zmiana_ = b[0] && b[18] ? (a[18] - a[0]) / 10.0f : NAN;
  }
  void zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "bme", &z_, sizeof(z_)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
    byl_ = true;
  }
  Bme280<MiekkieI2C> czip_, czip2_;
  bool jest2_ = false;
  int bledy2_ = 0;
  Zapis z_{};
  bool jest_ = false, mierzy_ = false, byl_ = false;
  int bledy_ = 0, ile_ = 0;
  uint32_t nast_ = 0, punkt_ms_ = 0;
  float suma_ = 0, zmiana_ = NAN;
};
inline CzujnikBme bme;
inline void CzujnikBme::start() {
  start_();
  bateria.wspolny = [](int io) { return (bme.z_.adres && bme.moj_io_(io)) || (obok && obok(io)); };
}

}  // namespace kolaj
#endif
