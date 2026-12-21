// =====================================================================
//  EspTool 2,8" - bateria mierzona układem INA219 albo INA3221 (napięcie i prąd)
//
//  Podłączenie jak w dawnych programach: SDA = IO23, SCL = IO22, adres 0x40, bocznik 0,1 oma.
//  IO23 to też linia MOSI karty SD, a IO16/IO17 zajmuje ekspander, dlatego INA219 ma własną,
//  programową magistralę: raz na sekundę piny są na ok. 1 ms odbierane karcie SD i zaraz
//  oddawane z dokładnie tymi samymi ustawieniami. Karta pracuje w tym samym wątku, więc
//  nigdy nie w tej samej chwili. Ruch karty na IO23 nie szkodzi układowi, bo SCL wtedy stoi.
//  Zamienione przewody i adresy 0x40-0x45 są sprawdzane same.
//
//  SCL może też być na IO19 (MISO karty SD; ina_scl: "19") - wtedy IO22 zostaje wolny dla DHT / DS. Układ rozpoznaje
//  tylko swój adres, a w ruchu karty IO23 stoi wysoko, gdy zmienia się IO19, więc się nie odezwie.
//
//  INA3221 ma trzy kanały (adresy 0x40-0x43, boczniki 0,1 oma): bateria to pierwszy kanał, na którym
//  napięcie wygląda na ogniwo Li-Ion.
//
//  Włącza się w pliku modułu: ina219: "1" (substitutions). Gdy SCL jest na IO22, nie szukamy tam DHT / DS.
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>
#include "driver/gpio.h"
#include "nvs.h"
#include "soc/gpio_periph.h"
#include "soc/gpio_struct.h"
#include "soc/io_mux_reg.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "czujniki.h"
#include "kociol.h"
#include "pamiec.h"

namespace kolaj {

// Programowa magistrala I2C na pinach pożyczanych na czas jednego odczytu
class MiekkieI2C {
 public:
  MiekkieI2C(int sda, int scl) : sda_(sda), scl_(scl) {
    wez_(sda_, a_);
    wez_(scl_, b_);
    esphome::delayMicroseconds(5);
    // układ mógł zostać w połowie bajtu: 9 taktów i STOP
    for (int i = 0; i < 9; i++) takt_(true);
    stop_();
  }
  ~MiekkieI2C() {
    oddaj_(scl_, b_);
    oddaj_(sda_, a_);
  }
  bool jest(uint8_t adres) {
    start_();
    bool ok = bajt_(adres << 1);
    stop_();
    return ok;
  }
  bool pisz(uint8_t adres, uint8_t rejestr, uint16_t v) {
    start_();
    bool ok = bajt_(adres << 1) && bajt_(rejestr) && bajt_(v >> 8) && bajt_(v & 0xFF);
    stop_();
    return ok;
  }
  bool czytaj(uint8_t adres, uint8_t rejestr, uint16_t &v) {
    start_();
    bool ok = bajt_(adres << 1) && bajt_(rejestr);
    if (ok) {
      start_();
      ok = bajt_(adres << 1 | 1);
    }
    if (ok) {
      v = odbierz_(true) << 8;
      v |= odbierz_(false);
    }
    stop_();
    return ok;
  }

 private:
  struct Pin {
    uint32_t mux, sel, pin;
    bool en, out;
  };
  static void wez_(int p, Pin &z) {
    z = {REG_READ(GPIO_PIN_MUX_REG[p]), GPIO.func_out_sel_cfg[p].val, GPIO.pin[p].val, (bool) (GPIO.enable >> p & 1), (bool) (GPIO.out >> p & 1)};
    GPIO.out_w1ts = 1UL << p;
    GPIO.func_out_sel_cfg[p].val = 0x100;  // zwykłe wyjście GPIO
    GPIO.pin[p].pad_driver = 1;            // otwarty dren
    PIN_INPUT_ENABLE(GPIO_PIN_MUX_REG[p]);
    REG_SET_BIT(GPIO_PIN_MUX_REG[p], FUN_PU);
    REG_CLR_BIT(GPIO_PIN_MUX_REG[p], FUN_PD);
    PIN_FUNC_SELECT(GPIO_PIN_MUX_REG[p], PIN_FUNC_GPIO);
    GPIO.enable_w1ts = 1UL << p;
  }
  static void oddaj_(int p, const Pin &z) {
    if (z.out) GPIO.out_w1ts = 1UL << p;
    else GPIO.out_w1tc = 1UL << p;
    GPIO.func_out_sel_cfg[p].val = z.sel;
    GPIO.pin[p].val = z.pin;
    if (z.en) GPIO.enable_w1ts = 1UL << p;
    else GPIO.enable_w1tc = 1UL << p;
    REG_WRITE(GPIO_PIN_MUX_REG[p], z.mux);
  }
  static void poziom_(int p, bool v) {
    if (v) GPIO.out_w1ts = 1UL << p;
    else GPIO.out_w1tc = 1UL << p;
    esphome::delayMicroseconds(3);
  }
  bool sda() const { return GPIO.in >> sda_ & 1; }
  bool takt_(bool bit) {
    poziom_(sda_, bit);
    poziom_(scl_, true);
    bool v = sda();
    poziom_(scl_, false);
    return v;
  }
  void start_() {
    poziom_(sda_, true);
    poziom_(scl_, true);
    poziom_(sda_, false);
    poziom_(scl_, false);
  }
  void stop_() {
    poziom_(sda_, false);
    poziom_(scl_, true);
    poziom_(sda_, true);
  }
  bool bajt_(uint8_t b) {
    for (int i = 7; i >= 0; i--) takt_(b >> i & 1);
    return !takt_(true);  // ACK = stan niski
  }
  uint8_t odbierz_(bool dalej) {
    uint8_t b = 0;
    for (int i = 0; i < 8; i++) b = b << 1 | takt_(true);
    takt_(!dalej);
    return b;
  }
  int sda_, scl_;
  Pin a_, b_;
};

struct BatUst {
  uint32_t magic;
  uint16_t pojemnosc;       // mAh
  uint8_t odwrotnie, rez;   // prąd liczony w drugą stronę (zamienione VIN+ / VIN-)
  float zuzyte, wladowane;  // mAh od wyzerowania
  float energia;            // Wh oddane
  uint32_t od;              // kiedy wyzerowano
  // v0.22 (zawsze dopisywać na końcu - starszy zapis wczytuje się bez tych pól)
  float mnoznik;            // kalibracja napięcia wg miernika, 0 = bez poprawki
  float proc;               // ostatni znany stan w %, 0 = nie wiadomo
};

class Bateria {
 public:
  static const int PUNKTOW = 144;  // wykres: co 10 minut, 24 h
  bool wl = false;                 // włączona w pliku modułu
  BatUst u{};
  float v = NAN, i = NAN, w = NAN;  // V; mA (dodatni = bateria oddaje prąd); W
  float proc = NAN, sr_i = NAN;     // %; prąd uśredniony z ok. minuty
  float vmin = NAN, vmax = NAN;
  int pin_scl = 22;                 // z pliku modułu (ina_scl)
  int sda = 23, scl = 22;
  bool trzy = false;                // INA3221
  int kanal = 0;                    // INA3221: kanał baterii 0..2
  float kv[3] = {NAN, NAN, NAN};    // INA3221: napięcia kanałów, V
  float ki[3] = {NAN, NAN, NAN};    // INA3221: prądy kanałów, mA (znak jak na płytce: VIN+ -> VIN-)
  uint8_t adres = 0;
  int16_t *wykres = nullptr;        // mV, 0 = brak; ostatni = najnowszy
  std::function<void(Kat, const std::string &)> log;

  bool jest() const { return adres && !std::isnan(v); }
  bool laduje() const { return sr_i < -15; }
  bool slaba() const { return jest() && proc < 15 && !laduje(); }
  const char *uklad() const { return trzy ? "INA3221" : "INA219"; }
  // ogniw w szeregu wg napięcia; 0 = to nie wygląda na baterię (np. 5 V za przetwornicą)
  static int ile_ogniw(float v) { return std::isnan(v) || v < 2.5f ? 0 : v < 4.5f ? 1 : v < 5.6f ? 0 : v < 8.8f ? 2 : v < 13.2f ? 3 : 0; }
  int ogniw() const { return ile_ogniw(v); }
  // minuty do rozładowania albo naładowania, -1 = nie wiadomo
  int zostalo() const {
    if (!jest() || std::isnan(proc) || std::isnan(sr_i) || fabsf(sr_i) < 15) return -1;
    const float mah = u.pojemnosc * (sr_i > 0 ? proc : 100 - proc) / 100;
    const float m = mah / fabsf(sr_i) * 60;
    return m > 30000 ? -1 : (int) m;
  }

  // v0.25: miejsce zapisane przez szukanie urządzeń - bez szukania
  void ustal(int d, int c, uint8_t x, bool t3) {
    pin_scl = d == 23 ? c : d;
    {
      MiekkieI2C m(d, c);
      m.pisz(x, 0, t3 ? 0x7727 : 0x3FFF);
    }
    v = i = w = proc = sr_i = vmin = vmax = NAN;
    trzy = t3;
    kanal = 0;
    znaleziono_(d, c, x);
  }
  void init() {
    nvs_handle_t h;
    size_t rozm = sizeof(u);
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "ust", &u, &rozm) == ESP_OK && rozm >= offsetof(BatUst, mnoznik) && u.magic == MAGIC;
      nvs_close(h);
    }
    if (!ok) {
      memset(&u, 0, sizeof(u));
      u.magic = MAGIC;
      u.pojemnosc = 2000;
    }
  }
  void zapisz() {
    if (!wl) return;
    zmiana_ = 0;
    if (!std::isnan(proc)) u.proc = proc;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "ust", &u, sizeof(u));
    nvs_commit(h);
    nvs_close(h);
  }
  void zmien() { zmiana_ = 5; }
  void zeruj(time_t teraz) {
    u.zuzyte = u.wladowane = u.energia = 0;
    u.od = teraz;
    vmin = vmax = v;
    zmien();
  }
  float mnoznik() const { return u.mnoznik > 0.5f ? u.mnoznik : 1; }
  // napięcie ma pokazywać tyle, co miernik: krok w woltach
  void popraw_napiecie(float krok) {
    if (!jest() || v < 1) return;
    u.mnoznik = std::min(1.1f, std::max(0.9f, mnoznik() * (v + krok) / v));
    v += krok;
    zmien();
  }
  void bez_poprawki() {
    u.mnoznik = 0;
    zmien();
  }
  void odwroc() {
    u.odwrotnie = !u.odwrotnie;
    if (!std::isnan(i)) i = -i;
    if (!std::isnan(sr_i)) sr_i = -sr_i;
    zmien();
  }

  // co sekundę
  void tick(time_t teraz, bool czas_ok) {
    if (!wl) return;
    if (zmiana_ && --zmiana_ == 0) zapisz();
    const uint32_t ms = esphome::millis();
    if (!adres) {
      if (szukano_ && ms - szukano_ < 10000) return;
      szukano_ = ms | 1;
      szukaj_();
      return;  // pierwszy pomiar dopiero za sekundę (średnia ze 128 próbek trwa ok. 140 ms)
    }
    uint16_t a = 0, b = 0;
    bool ok;
    {
      MiekkieI2C m(sda, scl);
      if (trzy) {
        uint16_t n[3] = {};
        ok = m.czytaj(adres, 2, n[0]) && m.czytaj(adres, 4, n[1]) && m.czytaj(adres, 6, n[2]);
        if (ok) {
          for (int k = 0; k < 3; k++) kv[k] = (int16_t) n[k] * 0.001f;  // 8 mV na krok, wynik od bitu 3
          // bateria mogła zostać przełożona na inny kanał
          if (!ile_ogniw(kv[kanal]))
            for (int k = 0; k < 3; k++)
              if (ile_ogniw(kv[k])) {
                kanal = k;
                v = i = w = proc = sr_i = vmin = vmax = NAN;
                ost_ = 0;
                break;
              }
          a = n[kanal];
          for (int k = 0; k < 3 && ok; k++) {
            uint16_t s = 0;
            ok = m.czytaj(adres, 1 + 2 * k, s);
            ki[k] = (int16_t) s * 0.05f;  // 40 uV na krok, wynik od bitu 3, bocznik 0,1 oma
            if (k == kanal) b = s;
          }
        }
      } else {
        ok = m.czytaj(adres, 2, a) && m.czytaj(adres, 1, b);
      }
    }
    if (!ok) {
      if (++bledy_ < 5) return;
      if (log) log(K_UWAGA, std::string("Bateria: ") + uklad() + " przestal odpowiadac");
      adres = 0;
      v = i = w = proc = sr_i = NAN;
      ost_ = 0;
      return;
    }
    bledy_ = 0;
    v = (trzy ? kv[kanal] : (a >> 3) * 0.004f) * mnoznik();
    // na 0,1 oma: INA219 10 uV = 0,1 mA; INA3221 40 uV = 0,4 mA, wynik od bitu 3
    i = (int16_t) b * (trzy ? 0.05f : 0.1f) * (u.odwrotnie ? -1 : 1);
    w = v * i / 1000;
    // podłączenie / odłączenie ładowarki: średnia od razu od nowa, inaczej po drodze przechodzi przez zero
    // i udaje koniec ładowania
    if (sr_i * i < 0 && fabsf(i - sr_i) > 100) sr_i = i;
    sr_i = std::isnan(sr_i) ? i : sr_i + (i - sr_i) / 60;
    if (!(v >= vmin)) vmin = v;
    if (!(v <= vmax)) vmax = v;
    if (ost_) {  // zliczanie ładunku
      const float h = (ms - ost_) / 3600000.0f;
      if (!std::isnan(proc) && u.pojemnosc) proc -= i * h / u.pojemnosc * 100;
      if (i > 0) u.zuzyte += i * h, u.energia += w * h;
      else u.wladowane -= i * h;
    }
    ost_ = ms;
    if (czas_ok && !u.od) u.od = teraz;
    if (trzy && ms - opisano_ > 10000) {
      opisano_ = ms;
      ESP_LOGI("bateria", "K1 %.3f V %.1f mA | K2 %.3f V %.1f mA | K3 %.3f V %.1f mA | bateria = K%d", kv[0], ki[0], kv[1], ki[1], kv[2], ki[2], kanal + 1);
    }
    licz_proc_(ms);
    if (ms - zapisano_ > 900000) zapisano_ = ms, zapisz();
    if (wykres && (!punkt_ || ms - punkt_ >= 600000)) {
      punkt_ = ms | 1;
      memmove(wykres, wykres + 1, (PUNKTOW - 1) * sizeof(int16_t));
      wykres[PUNKTOW - 1] = (int16_t) lroundf(v * 1000);
    }
    const bool s = slaba();
    if (s != byla_slaba_ && log && ms > 60000) {
      if (s) log(K_ALARM, esphome::str_sprintf("Slaba bateria: %.0f%% (%.2f V)", proc, v));
      byla_slaba_ = s;
    }
  }

 private:
  static const uint32_t MAGIC = 0x42415431;  // "BAT1"
  bool szukaj_() {
    static const uint8_t A[4] = {0x40, 0x41, 0x44, 0x45};
    // SCL na zwykłym pinie (z pliku albo zapisu), a potem na drugim możliwym (IO22 <-> IO19):
    // przełożony przewód znajduje się sam. Drugi pin tylko, gdy nie pracuje na nim czujnik.
    const int inny = pin_scl == 22 ? 19 : 22;
    bool wolny = true;
    for (int p = 0; p < 2; p++)
      if (pogoda::czujniki.io(p) == inny && pogoda::czujniki.tryb(p) != pogoda::PIN_SZUKAM) wolny = false;
    for (int proba = 0; proba < (wolny ? 4 : 2); proba++) {
      const int scl_ = proba < 2 ? pin_scl : inny, zamiana = proba & 1;
      const int d = zamiana ? scl_ : 23, c = zamiana ? 23 : scl_;
      MiekkieI2C m(d, c);
      // INA3221 przedstawia się numerem producenta i układu
      for (uint8_t x = 0x40; x <= 0x43; x++) {
        uint16_t pr = 0, nr = 0;
        if (!m.jest(x) || !m.czytaj(x, 0xFE, pr) || !m.czytaj(x, 0xFF, nr) || pr != 0x5449 || nr != 0x3220) continue;
        m.pisz(x, 0, 0x7727);  // trzy kanały, średnia z 64 pomiarów (ok. 0,4 s)
        trzy = true;
        kanal = 0;
        znaleziono_(d, c, x);
        return true;
      }
      for (uint8_t x : A) {
        uint16_t r = 0;
        if (!m.jest(x)) continue;
        // konfiguracja po resecie ma stałą wartość 0x399F - pewność, że to INA219
        const bool ina = m.pisz(x, 0, 0x8000) && m.czytaj(x, 0, r) && r == 0x399F;
        ESP_LOGI("bateria", "SDA IO%d, SCL IO%d: adres 0x%02X, konfiguracja 0x%04X%s", d, c, x, r, ina ? " = INA219" : "");
        if (!ina) continue;
        m.pisz(x, 0, 0x3FFF);  // 32 V, 320 mV na boczniku, średnia ze 128 pomiarów
        trzy = false;
        znaleziono_(d, c, x);
        return true;
      }
    }
    if (!zglosil_brak_) ESP_LOGW("bateria", "INA219 / INA3221 nie odpowiada na IO23 / IO%d", pin_scl);
    zglosil_brak_ = true;
    return false;
  }
  void znaleziono_(int d, int c, uint8_t x) {
    sda = d;
    scl = c;
    adres = x;
    pin_scl = d == 23 ? c : d;
    bledy_ = 0;
    for (int p = 0; p < 2; p++)  // pin czujnika zajęty przez miernik nie szuka już DHT / DS
      if (pogoda::czujniki.io(p) == d || pogoda::czujniki.io(p) == c) pogoda::czujniki.zajmij(p);
    if (!wykres) wykres = (int16_t *) calloc(PUNKTOW, sizeof(int16_t));
    if (log) log(K_OK, esphome::str_sprintf("Bateria: %s 0x%02X (SDA IO%d, SCL IO%d)", uklad(), x, d, c));
    ost_ = 0;
  }
  // Stan ogniwa: podczas ładowania napięcie jest podniesione, więc procent rośnie tylko o wpuszczone
  // mAh (licznik w tick). Przy pracy z baterii i w spoczynku powoli zbliża się do stanu z napięcia
  // (krzywa Li-Ion z poprawką na spadek przy poborze prądu), ale dopiero 10 minut po ładowaniu.
  void licz_proc_(uint32_t ms) {
    const int n = ogniw();
    if (!n) {
      proc = NAN;
      return;
    }
    static const float T[][2] = {{3.0f, 0}, {3.3f, 3}, {3.5f, 10}, {3.6f, 20}, {3.7f, 40}, {3.75f, 50}, {3.8f, 58}, {3.87f, 68}, {3.95f, 78}, {4.05f, 90}, {4.15f, 98}, {4.2f, 100}};
    const float x = v / n + sr_i / 1000 * 0.1f;
    float p = x <= T[0][0] ? 0 : 100;
    for (int k = 1; k < 12; k++)
      if (x > T[k - 1][0] && x <= T[k][0]) p = T[k - 1][1] + (x - T[k - 1][0]) / (T[k][0] - T[k - 1][0]) * (T[k][1] - T[k - 1][1]);
    if (sr_i < -15) ladowane_ = ms | 1;
    if (std::isnan(proc)) {
      if (ms < 5000) return;
      // po restarcie wraca zapamiętany stan, o ile bateria nie została wymieniona
      proc = u.proc > 0 && fabsf(u.proc - p) < 30 ? u.proc : p;
    } else if (sr_i < -15) {
      const bool pelna = v / n > 4.15f && -sr_i < u.pojemnosc * 0.05f && -i < u.pojemnosc * 0.05f;  // ładowarka kończy
      if (pelna) proc = 100;
      else proc = std::min(proc, 99.0f);
    } else if (fabsf(sr_i) < 15) {
      // moduł zawsze bierze ponad 100 mA, więc zerowy prąd baterii = działa z ładowarki,
      // a skoro ta już nie ładuje i napięcie jest wysokie - bateria jest pełna
      if (v / n > 4.05f && fabsf(i) < 30) proc = 100;
    } else if (!ladowane_ || ms - ladowane_ > 600000) {
      proc += (p - proc) / 1200;
    }
    proc = std::min(100.0f, std::max(0.0f, proc));
  }
  uint32_t ladowane_ = 0;
  uint32_t szukano_ = 0, ost_ = 0, punkt_ = 0, zapisano_ = 0, opisano_ = 0;
  int bledy_ = 0, zmiana_ = 0;
  bool zglosil_brak_ = false, byla_slaba_ = false;
};
inline Bateria bateria;

}  // namespace kolaj
