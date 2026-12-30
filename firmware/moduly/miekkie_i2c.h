#pragma once
// Miernik baterii INA219 / INA3221: magistrala i zapis ustawień wspólne dla programu głównego (bateria.h) i awaryjnego.
#include <algorithm>
#include "driver/gpio.h"
#include "soc/gpio_periph.h"
#include "soc/gpio_struct.h"
#include "soc/io_mux_reg.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"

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
  bool pisz1(uint8_t adres, uint8_t rejestr, uint8_t v) {  // rejestr jednobajtowy
    start_();
    bool ok = bajt_(adres << 1) && bajt_(rejestr) && bajt_(v);
    stop_();
    return ok;
  }
  // czy ktoś z zewnątrz trzyma linię w górze (zasilony moduł z rezystorami do 3,3 V); false = pusto albo zwarcie do masy
  static bool podciaga(int p) {
    Pin z;
    wez_(p, z);
    GPIO.enable_w1tc = 1UL << p;
    REG_CLR_BIT(GPIO_PIN_MUX_REG[p], FUN_PU);
    REG_SET_BIT(GPIO_PIN_MUX_REG[p], FUN_PD);
    esphome::delayMicroseconds(100);
    const bool v = GPIO.in >> p & 1;
    oddaj_(p, z);
    return v;
  }
  bool ciag(uint8_t adres, const uint8_t *b, int ile) {  // zapis bez numeru rejestru (PCF8574, rozkazy czujników)
    start_();
    bool ok = bajt_(adres << 1);
    for (int i = 0; i < ile && ok; i++) ok = bajt_(b[i]);
    stop_();
    return ok;
  }
  bool odbierz(uint8_t adres, uint8_t *b, int ile) {  // sam odczyt, nic nie zapisuje
    start_();
    const bool ok = bajt_(adres << 1 | 1);
    for (int i = 0; i < ile && ok; i++) b[i] = odbierz_(i + 1 < ile);
    stop_();
    return ok;
  }
  // v0.95: zapis rejestru, a zaraz po nim ciągły odczyt innego (MCP23017 z SEQOP = 1), bajt co ok. 18 us, przez najwyżej `us`.
  // Przerwania na tym rdzeniu stoją (jak przy zwykłym DHT). Zegar jest tu zwykłym wyjściem: podciągania nie zdążyłyby go podnieść.
  // dt = ile us od poprzedniego bajtu; wynik = ile bajtów, 0 = układ nie potwierdził
  int strumien(uint8_t adres, uint8_t rej, uint8_t v, uint8_t skad, uint8_t *b, uint8_t *dt, int ile, uint32_t us) {
    mhz_ = esphome::arch_get_cpu_freq_hz() / 1000000;
    int n = 0;
    esphome::InterruptLock blokada;
    GPIO.pin[scl_].pad_driver = 0;
    // jak szybko podciąganie podnosi SDA (zegar w dole, więc nikt tego nie weźmie za START); do tego dobieramy tempo
    GPIO.out_w1tc = 1UL << scl_;
    pauza_(esphome::arch_get_cpu_cycle_count(), 100);
    GPIO.out_w1tc = 1UL << sda_;
    pauza_(esphome::arch_get_cpu_cycle_count(), 150);
    const uint32_t r0 = esphome::arch_get_cpu_cycle_count();
    GPIO.out_w1ts = 1UL << sda_;
    uint32_t r1 = r0;
    while (!(GPIO.in >> sda_ & 1) && r1 - r0 < 20 * mhz_) r1 = esphome::arch_get_cpu_cycle_count();
    rosnie = (r1 - r0) * 100 / mhz_;
    // ekspander uznaje stan 1 dopiero przy 0,8 napięcia, czyli dużo później niż ESP32
    pis_ = std::min<uint32_t>(600, std::max<uint32_t>(250, rosnie * 2 + 90) + zapas);
    const uint32_t odc = std::min<uint32_t>(230, std::max<uint32_t>(195, rosnie + 110));  // powyżej 22 us na bajt bity się zlewają
    szybki_start_();
    bool ok = szybki_bajt_(adres << 1) && szybki_bajt_(rej) && szybki_bajt_(v);
    szybki_stop_();
    if (ok) {
      szybki_start_();
      ok = szybki_bajt_(adres << 1) && szybki_bajt_(skad);
      szybki_start_();
      ok = ok && szybki_bajt_(adres << 1 | 1);
      const uint32_t od = esphome::arch_get_cpu_cycle_count();
      uint32_t ost = od;
      for (bool koniec = !ok; !koniec;) {
        uint8_t x = 0;
        for (int i = 0; i < 8; i++) x = x << 1 | szybki_(true, 125, odc);
        const uint32_t t = esphome::arch_get_cpu_cycle_count();
        koniec = n + 1 >= ile || t - od > us * mhz_;
        szybki_(koniec, 125, odc);
        const uint32_t d = (t - ost + mhz_ / 2) / mhz_;
        // reszta z zaokrąglenia przechodzi na następny bajt
        ost += d * mhz_;
        b[n] = x, dt[n++] = d > 255 ? 255 : d;
      }
      szybki_stop_();
    }
    GPIO.pin[scl_].pad_driver = 1;
    return n;
  }
  uint32_t wolniej = 0;  // strumien(): dłuższy zegar, setne us na pół taktu (tylko do sprawdzania)
  uint32_t zapas = 0;   // strumien(): dłuższy zapis, gdy układ nie potwierdzał
  uint32_t rosnie = 0;  // po strumien(): czas narastania SDA w setnych us
  static void czekaj_us(uint32_t us) { esphome::delayMicroseconds(us); }
  static void czekaj(int ms) { esphome::delay(ms); }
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
  void zegar_() {  // v0.91: linia ze słabym podciąganiem rośnie wolniej, czekamy na nią (najwyżej ok. 60 us)
    poziom_(scl_, true);
    for (int i = 0; i < 30 && !(GPIO.in >> scl_ & 1); i++) esphome::delayMicroseconds(2);
    esphome::delayMicroseconds(1);
  }
  bool sda() const { return GPIO.in >> sda_ & 1; }
  bool takt_(bool bit) {
    poziom_(sda_, bit);
    zegar_();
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
  // czasy w setnych us
  void pauza_(uint32_t od, uint32_t cus) const {
    while (esphome::arch_get_cpu_cycle_count() - od < cus * mhz_ / 100) {}
  }
  bool szybki_(bool bit, uint32_t nisko, uint32_t caly) {
    nisko += wolniej, caly += 2 * wolniej;
    const uint32_t t = esphome::arch_get_cpu_cycle_count();
    if (bit) GPIO.out_w1ts = 1UL << sda_;
    else GPIO.out_w1tc = 1UL << sda_;
    pauza_(t, nisko);
    GPIO.out_w1ts = 1UL << scl_;
    pauza_(t, caly);
    const bool v = GPIO.in >> sda_ & 1;
    GPIO.out_w1tc = 1UL << scl_;
    return v;
  }
  void szybki_start_() {
    GPIO.out_w1ts = 1UL << sda_;
    pauza_(esphome::arch_get_cpu_cycle_count(), pis_);
    GPIO.out_w1ts = 1UL << scl_;
    pauza_(esphome::arch_get_cpu_cycle_count(), 80);
    GPIO.out_w1tc = 1UL << sda_;
    pauza_(esphome::arch_get_cpu_cycle_count(), 80);
    GPIO.out_w1tc = 1UL << scl_;
  }
  void szybki_stop_() {
    GPIO.out_w1tc = 1UL << sda_;
    pauza_(esphome::arch_get_cpu_cycle_count(), 150);
    GPIO.out_w1ts = 1UL << scl_;
    pauza_(esphome::arch_get_cpu_cycle_count(), 80);
    GPIO.out_w1ts = 1UL << sda_;
    pauza_(esphome::arch_get_cpu_cycle_count(), 150);
  }
  bool szybki_bajt_(uint8_t b) {  // zapis: dłuższy stan niski, bo dane podnosi samo podciąganie
    for (int i = 7; i >= 0; i--) szybki_(b >> i & 1, pis_, pis_ + 70);
    return !szybki_(true, pis_, pis_ + 70);
  }
  uint32_t mhz_ = 240, pis_ = 190;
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

}  // namespace kolaj
