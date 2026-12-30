#pragma once
// =====================================================================
//  Kompas i przechył (v0.88): GY-271 i MPU6050 na tych samych przewodach I2C co czujnik ciśnienia (czujnik_bme.h).
//  Moduł znajduje je sam i zapamiętuje miejsce (NVS kolaj_urz / ruch). Ekran: ruch_ekran.h. Tylko z Z_BME.
// =====================================================================
#ifdef Z_BME
#include "czujnik_bme.h"
#include "ruch_czip.h"

namespace kolaj {

class Ruch {
 public:
  float kier = NAN;   // stopnie od północy, po poprawce
  Przechyl p;
  float max_g = 0;
  bool kalibruje = false;
  int zostalo = 0;    // sekund kalibracji
  uint8_t zwrot = 0;  // rośnie po zmianie zestawu układów, ekran buduje się od nowa

  bool kompas() const { return z_.mag != KP_BRAK && ok_m_; }
  bool zyro() const { return z_.mpu && ok_z_; }
  bool jest() const { return kompas() || zyro(); }
  bool skalibrowany() const { return z_.kal_ok; }
  bool odwrocony() const { return z_.odwr; }
  bool na_pinie(int io) const { return jest() && (z_.sda == io || z_.scl == io); }
  int sda() const { return z_.sda; }
  const char *uklad() const { return nazwa_(z_.mag); }
  // v0.90: dwa kompasy różnych typów na tych samych przewodach (np. GY-271 i płytka GPS); każdy ma własną kalibrację
  const char *drugi() const { return kompas() && nast_() ? nazwa_(nast_()) : nullptr; }
  void zmien() {
    const uint8_t t = drugi() ? nast_() : 0;
    if (!t) return;
    MiekkieI2C m(z_.sda, z_.scl);
    if (!kompas_start(m, (KompasTyp) t)) {
      widac_[t] = false, zwrot++, wynik = "Drugi kompas nie odpowiada";
      return;
    }
    schowaj_(), wyjmij_(t);
    kalibruje = false, kier = NAN, zwrot++;
    zapisz_();
    koc.log(pogoda::K_OK, std::string(TL("Kompas: ")) + uklad());
  }

  void start() {
    CzujnikBme::obok = [](int io) { return ruch_pin(io); };
    size_t r = sizeof(z_);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &h) == ESP_OK) {
      r = sizeof(k_);
      if (nvs_get_blob(h, "kompasy", k_, &r) != ESP_OK || r != sizeof(k_)) for (auto &x : k_) x = {};
      r = sizeof(z_);
      if (nvs_get_blob(h, "ruch", &z_, &r) != ESP_OK || r != sizeof(z_) || z_.wersja != 1) z_ = {};
      nvs_close(h);
    }
    ustal_();
  }
  // szybko: ekran kompasu jest otwarty; zwykle co 200 ms
  void tick(uint32_t ms, bool szybko) {
    #ifdef POKAZ_WWW
    return;
    #endif
    if (ms < 8000) return;
    if (jest() && pin_gps_()) return zgub_();
    if (!z_.mag || !z_.mpu || !ok_m_ || !ok_z_) {
      if ((int32_t) (ms - szuk_) >= 0) szuk_ = ms + 30000, szukaj_();
    }
    if (kalibruje && (int32_t) (ms - kal_do_) >= 0) kalibracja_koniec();
    if (kalibruje) zostalo = (kal_do_ - ms) / 1000 + 1;
    if (!jest() || ms - ost_ < (szybko ? 180 : 1000)) return;
    const float dt = std::min(2.0f, (ms - ost_) / 1000.0f);
    ost_ = ms;
    MiekkieI2C m(z_.sda, z_.scl);
    Os3 a, b;
    bool dobrze = false;
    if (kompas() && kompas_czytaj(m, (KompasTyp) z_.mag, a)) {
      dobrze = true;
      if (kalibruje) zb_.dodaj(a);
      mag_(a, dt);
    }
    if (zyro() && mpu_czytaj(m, z_.mpu, a, b)) {
      dobrze = true;
      p.dodaj(a, b, dt);
      max_g = std::max(max_g, hypotf(p.gp, p.gb));
    }
    if (dobrze) dobry_ = ms;
    else if (ms - dobry_ > 20000) zgub_();
    else if (ms - dobry_ > 3000) {  // po zaniku zasilania układ trzeba uruchomić od nowa
      kier = p.przod = p.bok = NAN;
      if (kompas()) kompas_start(m, (KompasTyp) z_.mag);
      if (zyro()) mpu_start(m, z_.mpu);
    }
  }
  // układ z szukania urządzeń: 1 = kompas, 2 = żyroskop, 0 = coś innego
  int przyjmij(MiekkieI2C &m, int d, int c, uint8_t adres) {
    const KompasTyp t = kompas_poznaj(m, adres);
    const bool g = !t && mpu_poznaj(m, adres);
    if (!t && !g) return 0;
    if (jest() && (z_.sda != d || z_.scl != c)) return t ? 1 : 2;  // drugi komplet na innych pinach: zostaje pierwszy
    if (t && !widac_[t]) widac_[t] = true, zwrot++;
    if (t && ok_m_ && z_.mag != t) return 1;  // drugi kompas czeka na wybór, pracuje pierwszy
    if ((t && ok_m_ && z_.mag == t) || (g && ok_z_ && z_.mpu == adres)) return t ? 1 : 2;
    if (t ? !kompas_start(m, t) : !mpu_start(m, adres)) return t ? 1 : 2;
    const bool nowe = z_.sda != d || z_.scl != c || (t ? z_.mag != t : z_.mpu != adres);
    if (t && z_.mag != t) schowaj_(), wyjmij_(t);
    if (nowe && (z_.sda != d || z_.scl != c) && !jest()) z_.mag = KP_BRAK, z_.mpu = 0;
    z_.wersja = 1, z_.sda = d, z_.scl = c;
    if (t) z_.mag = t, ok_m_ = true;
    else z_.mpu = adres, ok_z_ = true, p.wolny = {};
    dobry_ = esphome::millis();
    zwrot++;
    for (int i = 0; i < 2; i++)
      if (moj_(i)) pogoda::czujniki.zajmij(i);
    if (nowe) zapisz_();
    koc.log(pogoda::K_OK, esphome::str_sprintf("%s 0x%02X (SDA IO%d, SCL IO%d)", t ? uklad() : "MPU6050", adres, d, c));
    return t ? 1 : 2;
  }

  void kalibracja() {
    if (kalibruje) return kalibracja_koniec();
    zb_ = {}, kalibruje = true, kal_do_ = esphome::millis() + 60000, zostalo = 60, wynik = nullptr;
  }
  const char *wynik = nullptr;
  void kalibracja_koniec() {
    kalibruje = false;
    if (!zb_.gotowe(z_.kal)) return void(wynik = "Za maly obrot, sprobuj jeszcze raz");
    z_.kal_ok = 1, sx_ = sy_ = NAN;
    wynik = "Kompas skalibrowany";
    zapisz_();
  }
  // obecny kierunek to naprawdę ten (GPS w jeździe albo 0 = północ)
  void ustaw(float naprawde) {
    if (std::isnan(kier)) return;
    z_.kor = kat360(z_.kor + naprawde - kier);
    kier = kat360(naprawde), sx_ = sy_ = NAN;
    zapisz_();
  }
  void odwroc() { z_.odwr = !z_.odwr, sx_ = sy_ = NAN, zapisz_(); }
  bool poziom() {
    if (!p.poziom()) return false;
    max_g = 0, z_.dol = p.dol, zapisz_();
    return true;
  }
  void obroc() { z_.os = p.os = (p.os + 1) & 3, zapisz_(); }

  #ifdef POKAZ_WWW
  void udawaj(bool k, bool g) {
    widac_[KP_HMC] = k && g;
    zwrot++;
    z_.mag = k ? KP_QMC : KP_BRAK, z_.mpu = g ? 0x68 : 0, z_.kal_ok = 1, z_.sda = 27, z_.scl = 22, ok_m_ = k, ok_z_ = g;
    kier = k ? 128 : NAN;
    p.przod = g ? 6 : NAN, p.bok = g ? -11 : NAN, p.gp = 0.12f, p.gb = -0.21f, p.obrot = 14, max_g = 0.48f;
  }
  #endif

 private:
  struct Zapis {
    uint8_t wersja = 0, sda = 0, scl = 0, mag = 0, mpu = 0, odwr = 0, os = 0, kal_ok = 0;
    KompasKal kal;
    float kor = 0;
    Os3 dol{0, 0, 1};
  };
  void ustal_() { p.dol = z_.dol, p.os = z_.os; }
  void mag_(const Os3 &a, float dt) {
    const float k = (z_.kal.kierunek(a, z_.odwr) + z_.kor) / 57.29578f, w = std::isnan(sx_) ? 1 : std::min(1.0f, dt * 2);
    if (w >= 1) sx_ = cosf(k), sy_ = sinf(k);
    else sx_ += (cosf(k) - sx_) * w, sy_ += (sinf(k) - sy_) * w;
    kier = kat360(atan2f(sy_, sx_) * 57.29578f);
  }
  // pin złącza czujników trzymany przez ten układ (miernik na tej samej parze zostaje właścicielem)
  bool moj_(int i) const {
    const int io = pogoda::czujniki.io(i);
    return (z_.sda == io || z_.scl == io) && !(bateria.miernik() && (bateria.sda == io || bateria.scl == io));
  }
  bool pin_gps_() const {
    for (int i = 0; i < 2; i++)
      if (moj_(i) && pogoda::czujniki.nasluch(i)) return true;
    return false;
  }
  static bool wolny_(int io) { return bme.na_pinie(io) || CzujnikBme::wolny(io); }
  static bool ruch_pin(int io);
  bool sprawdz_(int d, int c) {
    if (!d || d == c || !wolny_(d) || !wolny_(c)) return false;
    MiekkieI2C m(d, c);
    bool jest = false;
    if (z_.mag && !ok_m_ && m.jest(kompas_adres((KompasTyp) z_.mag))) jest |= przyjmij(m, d, c, kompas_adres((KompasTyp) z_.mag)) > 0;  // wybrany ma pierwszeństwo
    for (uint8_t x : {(uint8_t) 0x1E, (uint8_t) 0x0D, (uint8_t) 0x2C, (uint8_t) 0x68, (uint8_t) 0x69})
      if (m.jest(x)) jest |= przyjmij(m, d, c, x) > 0;
    return jest;
  }
  void szukaj_() {
    if (jest()) return void(sprawdz_(z_.sda, z_.scl));  // drugi układ dołącza do pierwszego
    if (sprawdz_(z_.sda, z_.scl)) return;
    if (bme.wykryty()) return void(sprawdz_(bme.sda(), bme.scl()));
    const int a = pogoda::czujniki.io(0), b = pogoda::czujniki.io(1);
    if (bateria.miernik() && sprawdz_(bateria.sda, bateria.scl)) return;
    if (sprawdz_(23, 19) || sprawdz_(19, 23) || sprawdz_(b, a) || sprawdz_(a, b)) return;
  }
  void zgub_() {
    for (int i = 0; i < 2; i++)
      if (moj_(i) && !pogoda::czujniki.gps(i) && !bme.na_pinie(pogoda::czujniki.io(i))) pogoda::czujniki.oddaj(i);
    ok_m_ = ok_z_ = kalibruje = false;
    for (bool &w : widac_) w = false;
    kier = p.przod = p.bok = NAN;
    zwrot++;
    koc.log(pogoda::K_UWAGA, TL("Kompas / zyroskop: brak odpowiedzi"));
  }
  void zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &h) != ESP_OK) return;
    schowaj_();
    nvs_set_blob(h, "kompasy", k_, sizeof(k_));
    if (nvs_set_blob(h, "ruch", &z_, sizeof(z_)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }
  struct Kal {
    KompasKal kal;
    float kor = 0;
    uint8_t ok = 0, odwr = 0, wolne[2] = {};
  };
  static const char *nazwa_(uint8_t t) { return t == KP_HMC ? "HMC5883L" : t == KP_QMCP ? "QMC5883P" : "QMC5883L"; }
  uint8_t nast_() const {  // następny widoczny kompas po bieżącym
    for (int i = 1; i < 3; i++) {
      const uint8_t t = (z_.mag - 1 + i) % 3 + 1;
      if (widac_[t]) return t;
    }
    return 0;
  }
  void schowaj_() {
    if (z_.mag && z_.mag < 4) k_[z_.mag] = {z_.kal, z_.kor, z_.kal_ok, z_.odwr};
  }
  void wyjmij_(uint8_t t) { z_.mag = t, z_.kal = k_[t].kal, z_.kor = k_[t].kor, z_.kal_ok = k_[t].ok, z_.odwr = k_[t].odwr, sx_ = sy_ = NAN; }
  Kal k_[4];
  bool widac_[4] = {};
  Zapis z_;
  KompasZbior zb_;
  bool ok_m_ = false, ok_z_ = false;
  float sx_ = NAN, sy_ = NAN;
  uint32_t ost_ = 0, szuk_ = 0, dobry_ = 0, kal_do_ = 0;
};
inline Ruch ruch;
inline bool Ruch::ruch_pin(int io) { return ruch.na_pinie(io); }

}  // namespace kolaj
#endif
