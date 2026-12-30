#pragma once
// Miernik baterii INA219 / INA3221: magistrala i zapis ustawień wspólne dla programu głównego (bateria.h) i awaryjnego.
#include "driver/gpio.h"
#include "soc/gpio_periph.h"
#include "soc/gpio_struct.h"
#include "soc/io_mux_reg.h"
#include "esphome/core/hal.h"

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
