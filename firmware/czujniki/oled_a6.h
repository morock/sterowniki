#pragma once
// KC868-A6: strony OLED 128x64 przełączane przyciskiem DOWNLOAD i testy po długim przyciśnięciu.
//   krótko = następna strona (podczas testu: przerwij), 1,5 s = test na stronie Przekaźniki albo Serwa.
// Test przekaźników rusza tylko wolne 4 i 5. Biegi 1-3 dołączają się wyłącznie po włączeniu
// przełącznika w ustawieniach i w trybie Auto; przekaźnika 6 (zasilanie) test nie rusza nigdy.
// Bez zależności od ESPHome, żeby dało się sprawdzić na komputerze (narzedzia/test_oled_a6.cpp).
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>

namespace a6 {
enum Strona { S_REK = 0, S_OT, S_TEMP, S_BMP, S_DHT, S_DS, S_WE, S_PRZEK, S_SERWA, S_SYSTEM, STRON };

struct Dane {
  std::string godzina, ip, tryb, ostrzezenie, bmp_typ, wersja;
  int przeplyw = 0;
  float punkt[4] = {NAN, NAN, NAN, NAN};
  float bmp_t = NAN, bmp_p = NAN;
  float dht_t[4] = {NAN, NAN, NAN, NAN}, dht_h[4] = {NAN, NAN, NAN, NAN};
  float ds[4] = {NAN, NAN, NAN, NAN};
  bool we[6] = {}, przek[6] = {};  // przek = cewka włączona
  bool serwa = false;
  int serwo_nr = 0, serwo_krok = 0;  // trwający test serw: nr 1-16, krok 0-2; 0 = bez testu
  uint32_t praca_min = 0;
  // OpenTherm (kc868a6_opentherm.yaml)
  bool ot_jest = false;
  std::string ot_stan;
  float ot_naw = NAN, ot_wyw = NAN, ot_pnaw = NAN, ot_pwyw = NAN;
  int ot_kod = -1;
};

// przekaźniki po kolei: 1 s włączony, 0,5 s przerwy; na końcu stan sprzed testu
class TestPrzekaznikow {
 public:
  std::function<void(int nr, bool wl)> ustaw;  // nr 1-5; dla 1-3 najpierw puszcza pozostałe biegi
  std::function<bool(int nr)> stan;            // stan 4 i 5 przed testem
  std::function<bool()> biegi_wolno;           // przełącznik włączony i tryb Auto
  std::function<void()> koniec;
  bool trwa() const { return nr_ > 0; }
  int nr() const { return nr_; }
  bool wlaczony() const { return wl_; }
  void start(uint32_t ms) {
    if (trwa()) return;
    przed_[0] = stan(4), przed_[1] = stan(5);
    ustaw(4, false), ustaw(5, false);
    nr_ = biegi_wolno() ? 1 : 4;
    od_ = ms, wl_ = false;
  }
  void tick(uint32_t ms) {
    if (!trwa()) return;
    if (nr_ <= 3 && !biegi_wolno()) {  // ktoś zmienił bieg albo wyłączył zgodę: biegi od razu zostawiamy
      if (wl_) ustaw(nr_, false);
      wl_ = false, nr_ = 4, od_ = ms;
      return;
    }
    if (ms - od_ < (wl_ ? 1000u : 500u)) return;
    od_ = ms;
    if (!wl_) {
      wl_ = true, ustaw(nr_, true);
      return;
    }
    wl_ = false, ustaw(nr_, false);
    if (++nr_ > 5) zakoncz_();
  }
  void przerwij() {
    if (!trwa()) return;
    if (wl_) ustaw(nr_, false);
    zakoncz_();
  }

 private:
  void zakoncz_() {
    nr_ = 0, wl_ = false;
    ustaw(4, przed_[0]), ustaw(5, przed_[1]);
    if (koniec) koniec();
  }
  int nr_ = 0;
  bool wl_ = false, przed_[2] = {};
  uint32_t od_ = 0;
};

class Ekrany {
 public:
  static const uint32_t DLUGO = 1500, AUTO_CO = 15000, RECZNIE = 120000;
  TestPrzekaznikow przekazniki;
  std::function<void()> serwa_start, serwa_stop;
  std::function<bool()> serwa_test;  // trwa test serw
  int strona = S_REK;
  bool opentherm = false;  // bez OpenTherm jego strony nie ma
  bool testuje() const { return przekazniki.trwa() || (serwa_test && serwa_test()); }
  // stan przycisku; true = narysuj od razu
  bool przycisk(bool wcisniety, uint32_t ms) {
    if (wcisniety) {
      trzyma_ = true, zuzyty_ = false, trzyma_od_ = ms;
      if (testuje()) {  // samo dotknięcie przerywa test, strona zostaje
        przerwij();
        zuzyty_ = true, od_ = ms, reczna_ = true;
        return true;
      }
      return false;
    }
    const bool krotko = trzyma_ && !zuzyty_;
    trzyma_ = false;
    if (!krotko) return false;
    strona = nast_(strona), od_ = ms, reczna_ = true;
    return true;
  }
  // co 100 ms; true = narysuj od razu
  bool tick(uint32_t ms, const Dane &d) {
    przekazniki.tick(ms);
    bool rysuj = false;
    if (trzyma_ && !zuzyty_ && ms - trzyma_od_ >= DLUGO) {
      zuzyty_ = true, od_ = ms, reczna_ = true, rysuj = true;
      if (strona == S_PRZEK) przekazniki.start(ms);
      if (strona == S_SERWA && d.serwa && serwa_start) serwa_start();
    }
    const int znak = przekazniki.nr() * 2 + przekazniki.wlaczony() + 100 * (d.serwo_nr * 3 + d.serwo_krok);
    if (znak != znak_) znak_ = znak, rysuj = true;
    if (testuje() || trzyma_) {
      od_ = ms;
      return rysuj;
    }
    if (ms - od_ > (reczna_ ? RECZNIE : AUTO_CO)) {
      od_ = ms, rysuj = true;
      if (reczna_) strona = S_REK, reczna_ = false;
      else
        do strona = nast_(strona);
        while (!sama_(strona, d));
    }
    return rysuj;
  }
  void przerwij() {
    przekazniki.przerwij();
    if (serwa_test && serwa_test() && serwa_stop) serwa_stop();
  }

  // Ekran: print / prostokat / wypelnij (cienka nakładka na display::Display w YAML)
  template<class E> void rysuj(E &e, const Dane &d) const {
    static const char *const T[STRON] = {"Rekuperacja", "OpenTherm", "Temperatury", "Ciśnienie", "DHT22", "DS18B20",
                                         "Wejścia", "Przekaźniki", "Serwa", "Sterownik"};
    e.lewo(0, 0, d.godzina), e.prawo(127, 0, T[strona]);
    switch (strona) {
      case S_REK:
        e.duzy(0, 16, d.tryb);
        if (!d.ostrzezenie.empty()) return dwie_(e, d.ostrzezenie);
        e.lewo(0, 44, f_("%d m3/h", d.przeplyw));
        return e.prawo(127, 44, d.serwa ? "serwa: OK" : "serwa: brak");
      case S_OT:
        if (!d.ot_jest) return e.lewo(0, 20, "brak połączenia"), dwie_(e, d.ot_stan.rfind("Cisza", 0) == 0 ? "cisza na linii, sprawdź przewody" : d.ot_stan);
        e.lewo(0, 14, "nawiew"), e.prawo(127, 14, para_(d.ot_naw, d.ot_pnaw));
        e.lewo(0, 26, "wywiew"), e.prawo(127, 26, para_(d.ot_wyw, d.ot_pwyw));
        e.lewo(0, 38, "m3/h / Pa");
        return e.lewo(0, 50, d.ot_kod < 0 ? "kod: -" : d.ot_kod == 3 ? "kod 3: opór nawiewu" : d.ot_kod == 6 ? "kod 6: opór wywiewu" : f_("kod: %d", d.ot_kod));
      case S_TEMP: {
        static const char *const N[4] = {"czerpnia", "nawiew", "wyciąg", "wyrzut"};
        for (int i = 0; i < 4; i++) e.lewo(0, 14 + i * 12, N[i]), e.prawo(127, 14 + i * 12, st_(d.punkt[i]));
        return;
      }
      case S_BMP:
        if (std::isnan(d.bmp_p)) return e.lewo(0, 26, "brak czujnika BMP");
        e.duzy(0, 16, f_("%.0f hPa", d.bmp_p));
        e.lewo(0, 44, st_(d.bmp_t));
        return e.prawo(127, 44, d.bmp_typ);
      case S_DHT:
        for (int i = 0; i < 4; i++) {
          e.lewo(0, 14 + i * 12, f_("%d", i + 1));
          e.prawo(76, 14 + i * 12, st_(d.dht_t[i]));
          e.prawo(127, 14 + i * 12, std::isnan(d.dht_h[i]) ? "-" : f_("%.0f %%", d.dht_h[i]));
        }
        return;
      case S_DS:
        for (int i = 0; i < 4; i++) e.lewo(0, 14 + i * 12, f_("%d", i + 1)), e.prawo(127, 14 + i * 12, st_(d.ds[i]));
        return;
      case S_WE:
        pola_(e, d.we);
        return e.lewo(0, 50, "pełne = zwarte");
      case S_PRZEK:
        pola_(e, d.przek);
        if (!przekazniki.trwa()) return e.lewo(0, 50, przekazniki.biegi_wolno() ? "trzymaj: test 1-5" : "trzymaj: test 4 i 5");
        return e.lewo(0, 50, f_("test %d, naciśnij: stop", przekazniki.nr()));
      case S_SERWA: {
        static const char *const K[3] = {"minimum", "maksimum", "powrót"};
        if (!d.serwa) return e.lewo(0, 26, "brak modułu PCA9685");
        if (!d.serwo_nr) return e.duzy(0, 16, "16 serw"), e.lewo(0, 50, "trzymaj: test po kolei");
        e.duzy(0, 16, f_("Serwo %d", d.serwo_nr));
        e.lewo(0, 38, K[d.serwo_krok]);
        return e.lewo(0, 50, "naciśnij: stop");
      }
      default:
        e.lewo(0, 14, "Bociek v" + d.wersja), e.lewo(0, 26, d.ip);
        e.lewo(0, 38, f_("praca %ud %02u:%02u", (unsigned) (d.praca_min / 1440), (unsigned) (d.praca_min / 60 % 24),
                         (unsigned) (d.praca_min % 60)));
        return e.lewo(0, 50, d.ostrzezenie.empty() ? "bez ostrzeżeń" : d.ostrzezenie);
    }
  }

 private:
  int nast_(int s) const {
    s = (s + 1) % STRON;
    return s == S_OT && !opentherm ? s + 1 : s;
  }
  static std::string para_(float a, float b) { return (std::isnan(a) ? "-" : f_("%.0f", a)) + " / " + (std::isnan(b) ? "-" : f_("%.0f", b)); }
  template<class... A> static std::string f_(const char *wzor, A... a) {
    char t[48];
    snprintf(t, sizeof(t), wzor, a...);
    return t;
  }
  // dłuższe ostrzeżenie w dwóch wierszach, łamane na spacji
  template<class E> static void dwie_(E &e, const std::string &s) {
    const size_t k = s.size() > 20 ? s.rfind(' ', 20) : std::string::npos;
    e.lewo(0, 38, s.substr(0, k));
    if (k != std::string::npos) e.lewo(0, 50, s.substr(k + 1));
  }
  static std::string st_(float v) { return std::isnan(v) ? "-" : f_("%.1f °C", v); }
  static bool jest_(const float *t) { return !std::isnan(t[0]) || !std::isnan(t[1]) || !std::isnan(t[2]) || !std::isnan(t[3]); }
  // strony, które pokazują się same (bez testów i bez pustych czujników)
  static bool sama_(int s, const Dane &d) {
    switch (s) {
      case S_BMP: return !std::isnan(d.bmp_p);
      case S_DHT: return jest_(d.dht_t);
      case S_DS: return jest_(d.ds);
      case S_WE: case S_PRZEK: case S_SERWA: return false;
      default: return true;
    }
  }
  template<class E> static void pola_(E &e, const bool *wl) {
    for (int i = 0; i < 6; i++) e.pole(i * 21 + 1, 20, 19, 22, f_("%d", i + 1), wl[i]);
  }
  bool trzyma_ = false, zuzyty_ = false, reczna_ = false;
  uint32_t trzyma_od_ = 0, od_ = 0;
  int znak_ = 0;
};
inline Ekrany ekrany;
inline std::function<Dane()> dane = [] { return Dane(); };  // wypełnia YAML
inline std::function<void(Dane &)> dopisz;  // kc868a6_opentherm.yaml
}  // namespace a6
