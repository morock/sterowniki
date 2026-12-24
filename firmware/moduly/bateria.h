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
//  Płytka z dzielnikiem na wejściu ADC (3,5"): ina219: "2", napięcie podaje czujnik do bateria.surowe.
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
#include "jezyk.h"
#include "driver/gpio.h"
#ifdef PLYTKA35
#include "driver/rtc_io.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#endif
#include "esp_attr.h"
#include "esp_sleep.h"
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

#include "oszczedzanie.h"
#include "ogniwo.h"
#include "trwaly.h"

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

// v0.29: ochrona przed rozładowaniem. Ten zapis przetrwa głęboki sen (nie przetrwa odłączenia zasilania).
struct BatSen {
  uint8_t spi;                // 1 = moduł śpi albo właśnie się z tego snu obudził
  uint8_t sda, scl, adres, trzy, kanal, odwrotnie;
  float mnoznik;
  float prad, nap;            // zmierzone pod koniec snu: mA, V
  // v0.46: sen z oszczędności (oszczedzanie.h); czasy w sekundach od 1970, 0 = nie dotyczy
  uint8_t oszcz;              // 1 = bateria jest w porządku, moduł spał, bo nikt go nie używał
  uint8_t sam;                // 1 = obudził się sam, sprawdzić ostrzeżenia przy ciemnym ekranie
  uint32_t od, pobudka, kontrola;
};
static RTC_DATA_ATTR BatSen bat_sen;
// średni pobór prądu w każdym stopniu oszczędzania, mA (zostaje po śnie, znika po odłączeniu zasilania)
struct BatPobor {
  float ma[4];
  uint32_t n[4];
};
static RTC_DATA_ATTR BatPobor bat_pobor;
static RTC_DATA_ATTR uint32_t bat_sen_od;  // v0.48: od kiedy śpi, do doliczenia snu; zeruje się po użyciu
inline void pobor_dodaj(int st, float ma) {
  if (st < 0 || st > 3 || std::isnan(ma)) return;
  auto &n = bat_pobor.n[st];
  if (n < 600) n++;
  bat_pobor.ma[st] += (ma - bat_pobor.ma[st]) / n;
}
inline uint64_t sen_us() {  // na ile zasnąć
  if (!bat_sen.oszcz) return 600ULL * 1000000ULL;
  return osz_drzemka(::time(nullptr), bat_sen.pobudka, bat_sen.kontrola, bat_sen.adres != 0) * 1000000ULL;
}
// Sen z oszczędności, po przebudzeniu przez zegar: true = pora wstać (budzik albo sprawdzenie ostrzeżeń).
inline bool sen_pora() {
  const uint32_t t = ::time(nullptr);
  if (bat_sen.pobudka && t + 5 >= bat_sen.pobudka) return true;
  if (bat_sen.kontrola && t + 5 >= bat_sen.kontrola) return bat_sen.sam = 1, true;
  return false;
}
#ifdef CONFIG_IDF_TARGET_ESP32
// piny CYD 2,8": dotyk IO36, podświetlenie IO21 (w kociol.yaml jeszcze DC ekranu IO2); 3,5" rezystancyjny ma podświetlenie na IO27
#ifdef PLYTKA35R
static const gpio_num_t SEN_DOTYK = GPIO_NUM_36, SEN_PODSWIETLENIE = GPIO_NUM_27;
#else
static const gpio_num_t SEN_DOTYK = GPIO_NUM_36, SEN_PODSWIETLENIE = GPIO_NUM_21;
#endif
#define SEN_TRZYMA
static const bool SEN_UMIE = true;
inline void sen_ciemno() {  // moduł obudził się sam: podświetlenie zostaje zgaszone do decyzji w kociol.yaml
  gpio_reset_pin(SEN_PODSWIETLENIE);
  gpio_set_direction(SEN_PODSWIETLENIE, GPIO_MODE_OUTPUT);
  gpio_set_level(SEN_PODSWIETLENIE, 0);
  gpio_hold_en(SEN_PODSWIETLENIE);
}

// Głęboki sen: budzi dotknięcie ekranu, a co 10 minut zegar (tylko sprawdzenie, czy ładuje).
inline void sen_start() {
  gpio_hold_dis(SEN_PODSWIETLENIE);
  gpio_reset_pin(SEN_PODSWIETLENIE);
  gpio_set_direction(SEN_PODSWIETLENIE, GPIO_MODE_OUTPUT);
  gpio_set_level(SEN_PODSWIETLENIE, 0);
  gpio_hold_en(SEN_PODSWIETLENIE);
  gpio_deep_sleep_hold_en();
  // trzymany palec: czekamy na puszczenie, inaczej moduł obudziłby się od razu
  gpio_set_direction(SEN_DOTYK, GPIO_MODE_INPUT);
  for (int k = 0; k < 100 && !gpio_get_level(SEN_DOTYK); k++) esphome::delay(20);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_ext0_wakeup(SEN_DOTYK, 0);
  esp_sleep_enable_timer_wakeup(sen_us());
  esp_deep_sleep_start();
}

// Zaraz po starcie, przed ekranem i Wi-Fi: true = spać dalej, nie ma po co uruchamiać reszty.
inline bool sen_sprawdz() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(SEN_PODSWIETLENIE);
  const auto powod = esp_sleep_get_wakeup_cause();
  if (powod != ESP_SLEEP_WAKEUP_EXT0 && powod != ESP_SLEEP_WAKEUP_TIMER) {
    bat_sen = {};
    return false;
  }
  if (!bat_sen.spi) return false;
  if (bat_sen.oszcz) {
    if (powod == ESP_SLEEP_WAKEUP_EXT0 || sen_pora()) return bat_sen.spi = 0, false;
    if (!bat_sen.adres) return true;
  }
  if (!bat_sen.adres) return false;
  uint16_t a = 0, b = 0;
  bool ok;
  {
    // INA3221 uśrednia ok. 7 s, więc rejestry trzymają jeszcze pomiar ze snu
    MiekkieI2C m(bat_sen.sda, bat_sen.scl);
    ok = m.czytaj(bat_sen.adres, bat_sen.trzy ? 2 + 2 * bat_sen.kanal : 2, a) &&
         m.czytaj(bat_sen.adres, bat_sen.trzy ? 1 + 2 * bat_sen.kanal : 1, b);
  }
  if (!ok) return bat_sen.oszcz;  // bez pomiaru normalny start, a przy zwykłym oszczędzaniu dalszy sen
  bat_sen.nap = (bat_sen.trzy ? (int16_t) a * 0.001f : (a >> 3) * 0.004f) * bat_sen.mnoznik;
  bat_sen.prad = (int16_t) b * (bat_sen.trzy ? 0.05f : 0.1f) * (bat_sen.odwrotnie ? -1 : 1);
  if (bat_sen.oszcz) {
    if (bat_sen.prad < -15) return bat_sen.spi = 0, false;                // podłączona ładowarka
    pobor_dodaj(3, bat_sen.prad);
    return true;
  }
  if (bat_sen.prad < -15) return false;                                   // ładuje się
  if (powod == ESP_SLEEP_WAKEUP_EXT0 && bat_sen.nap >= 3.1f) return false;   // dotyk i jest jeszcze z czego
  return true;
}
#elif defined(PLYTKA35)
// 3,5" JC3248W535 (ESP32-S3, v0.32): podświetlenie IO1, dotyk zgłasza się na IO3, przycisk BOOT IO0,
// bateria przez dzielnik na IO5. Prądu nie znamy: ładowarkę poznajemy po napięciu, które skacze w górę.
static const gpio_num_t SEN_DOTYK = GPIO_NUM_3, SEN_BOOT = GPIO_NUM_0, SEN_PODSWIETLENIE = GPIO_NUM_1;
#define SEN_TRZYMA
static const bool SEN_UMIE = true;
inline void sen_ciemno() {  // moduł obudził się sam: podświetlenie zostaje zgaszone do decyzji w kociol.yaml
  gpio_reset_pin(SEN_PODSWIETLENIE);
  gpio_set_direction(SEN_PODSWIETLENIE, GPIO_MODE_OUTPUT);
  gpio_set_level(SEN_PODSWIETLENIE, 0);
  gpio_hold_en(SEN_PODSWIETLENIE);
}

inline void sen_start() {
  gpio_hold_dis(SEN_PODSWIETLENIE);
  gpio_reset_pin(SEN_PODSWIETLENIE);
  gpio_set_direction(SEN_PODSWIETLENIE, GPIO_MODE_OUTPUT);
  gpio_set_level(SEN_PODSWIETLENIE, 0);
  gpio_hold_en(SEN_PODSWIETLENIE);
  gpio_deep_sleep_hold_en();
  uint64_t piny = 0;
  for (gpio_num_t p : {SEN_DOTYK, SEN_BOOT}) {
    rtc_gpio_init(p);
    rtc_gpio_set_direction(p, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pulldown_dis(p);
    rtc_gpio_pullup_en(p);
  }
  for (int k = 0; k < 100 && !(rtc_gpio_get_level(SEN_DOTYK) && rtc_gpio_get_level(SEN_BOOT)); k++) esphome::delay(20);
  // pin, który stoi nisko bez dotykania, budziłby moduł w kółko - wtedy zostaje drugi
  for (gpio_num_t p : {SEN_DOTYK, SEN_BOOT})
    if (rtc_gpio_get_level(p)) piny |= 1ULL << p;
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // podciąganie pinów w czasie snu
  if (piny) esp_sleep_enable_ext1_wakeup(piny, ESP_EXT1_WAKEUP_ANY_LOW);
  esp_sleep_enable_timer_wakeup(sen_us());
  esp_deep_sleep_start();
}

// napięcie na IO5 (ADC1, kanał 4) zaraz po starcie; NAN = nie udało się
inline float sen_adc() {
  adc_oneshot_unit_handle_t j = nullptr;
  adc_oneshot_unit_init_cfg_t u = {};
  u.unit_id = ADC_UNIT_1;
  if (adc_oneshot_new_unit(&u, &j) != ESP_OK) return NAN;
  adc_oneshot_chan_cfg_t c = {};
  c.atten = ADC_ATTEN_DB_12;
  c.bitwidth = ADC_BITWIDTH_DEFAULT;
  adc_cali_curve_fitting_config_t k = {};
  k.unit_id = ADC_UNIT_1;
  k.chan = ADC_CHANNEL_4;
  k.atten = ADC_ATTEN_DB_12;
  k.bitwidth = ADC_BITWIDTH_DEFAULT;
  adc_cali_handle_t kal = nullptr;
  int suma = 0, ile = 0;
  if (adc_oneshot_config_channel(j, ADC_CHANNEL_4, &c) == ESP_OK && adc_cali_create_scheme_curve_fitting(&k, &kal) == ESP_OK) {
    for (int n = 0; n < 32; n++) {
      int mv = 0;
      if (adc_oneshot_get_calibrated_result(j, kal, ADC_CHANNEL_4, &mv) == ESP_OK) suma += mv, ile++;
    }
    adc_cali_delete_scheme_curve_fitting(kal);
  }
  adc_oneshot_del_unit(j);
  return ile ? suma / 1000.0f / ile : NAN;
}
static const float SEN_DZIELNIK = 1.80f;  // jak przy czujniku bat_adc w panel35.yaml

inline bool sen_sprawdz() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis(SEN_PODSWIETLENIE);
  const auto powod = esp_sleep_get_wakeup_cause();
  if (powod != ESP_SLEEP_WAKEUP_EXT1 && powod != ESP_SLEEP_WAKEUP_TIMER) {
    bat_sen = {};
    return false;
  }
  for (gpio_num_t p : {SEN_DOTYK, SEN_BOOT}) rtc_gpio_deinit(p);
  if (!bat_sen.spi) return false;
  if (bat_sen.oszcz && (powod == ESP_SLEEP_WAKEUP_EXT1 || sen_pora())) return bat_sen.spi = 0, false;
  const float x = sen_adc() * SEN_DZIELNIK * bat_sen.mnoznik;
  if (std::isnan(x)) return bat_sen.oszcz;  // bez pomiaru normalny start, a przy zwykłym oszczędzaniu dalszy sen
  const float przed = bat_sen.nap;   // z poprzedniego pomiaru w czasie snu, 0 = pierwszy
  bat_sen.nap = x;
  if (przed > 0 && x > przed + 0.15f) {                              // ładowarka: w spoczynku ogniwo tyle nie rośnie
    if (bat_sen.oszcz) bat_sen.spi = 0;
    return false;
  }
  if (bat_sen.oszcz) return true;
  if (x > 3.8f) return false;                                        // naładowana albo wymieniona
  return !(powod == ESP_SLEEP_WAKEUP_EXT1 && x >= 3.1f);             // dotyk i jest jeszcze z czego
}
#else
// 7" (ESP32-S3) i 4,3" (ESP32-P4) mają inne piny i inne budzenie: bez usypiania
static const bool SEN_UMIE = false;
inline void sen_ciemno() {}
inline void sen_start() {}
inline bool sen_sprawdz() { return false; }
#endif

class Bateria {
 public:
  static const int PUNKTOW_24 = 144, PUNKTOW_3D = 432, PUNKTOW = 1008;  // wykres: co 10 minut
  static const int CYKLOW = 10;
  using Cykl = BatCykl;
  Ogniwo nauka;                    // v0.48: pojemność, opór i krzywa poznane z pomiarów (ogniwo.h)
  TestBaterii test;
  bool ladowarka_nowa = false;     // świeżo sprawdzona ładowarka: ekran pokazuje wynik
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
  bool adc = false;                 // v0.31: płytka z dzielnikiem na ADC (ina219: "2"): samo napięcie, bez prądu
  float surowe = NAN;               // adc: napięcie z czujnika, V
  bool ladowarka = false;           // adc: podłączona ładowarka, poznana po napięciu
  int16_t *wykres = nullptr;        // mV, 0 = brak; ostatni = najnowszy
  uint8_t *wykres_p = nullptr;      // % + 1, 0 = brak; te same punkty
  uint32_t punktow = 0;             // ile punktów doszło od startu (do odświeżania wykresu)
  std::function<void(Kat, const std::string &)> log;

  bool jest() const { return adres && !std::isnan(v); }
  bool laduje() const { return adc ? ladowarka && proc < 99 : sr_i < -15; }
  // v0.29: próg uśpienia w V na ogniwo, 0 = bez ochrony (bat_sen w pliku modułu)
  float prog = 0;
  float na_ogniwo() const { return ogniw() ? v / ogniw() : NAN; }
  bool z_baterii() const { return jest() && (adc ? !ladowarka : i > 15); }
  // blisko progu: ekran gaśnie po minucie
  bool oszczedza() const { return prog > 2 && z_baterii() && na_ogniwo() < prog + 0.2f; }
  // raz na sekundę po tick(); bezczynny = ms od ostatniego dotknięcia
  bool pora_spac(uint32_t bezczynny) {
    if (prog < 2 || !jest() || !ogniw()) return nisko_ = krytycznie_ = 0, false;
    if (i < -15) {
      if (++laduje_s_ >= 10) bat_sen.spi = 0;
    } else {
      laduje_s_ = 0;
    }
    if (!z_baterii()) return nisko_ = krytycznie_ = 0, false;
    // po przebudzeniu napięcie odbija, dlatego do ładowania próg jest wyższy
    nisko_ = na_ogniwo() < prog + (bat_sen.spi ? 0.2f : 0) ? nisko_ + 1 : 0;
    krytycznie_ = na_ogniwo() < 3.0f ? krytycznie_ + 1 : 0;
    return (nisko_ >= 10 && bezczynny >= 60000) || (krytycznie_ >= 3 && esphome::millis() > 20000);
  }
  // przed snem: miejsce miernika do pamięci RTC, INA3221 na długą średnią
  void przed_snem() {
    bat_sen = {1, (uint8_t) sda, (uint8_t) scl, adres, trzy, (uint8_t) kanal, u.odwrotnie, mnoznik(), 0, 0, 0, 0, (uint32_t) ::time(nullptr), 0, 0};
    bat_sen_od = ::time(nullptr);
    if (!trzy || !adres) return;
    MiekkieI2C m(sda, scl);
    m.pisz(adres, 0, 0x7F27);
  }
  bool slaba() const { return jest() && proc < 15 && !laduje(); }
  const char *uklad() const { return adc ? "ADC" : trzy ? "INA3221" : "INA219"; }
  // ogniw w szeregu wg napięcia; 0 = to nie wygląda na baterię (np. 5 V za przetwornicą)
  static int ile_ogniw(float v) { return std::isnan(v) || v < 2.5f ? 0 : v < 4.5f ? 1 : v < 5.6f ? 0 : v < 8.8f ? 2 : v < 13.2f ? 3 : 0; }
  int ogniw() const { return ile_ogniw(v); }
  // minuty do rozładowania albo naładowania, -1 = nie wiadomo
  int zostalo() const {
    if (!jest() || std::isnan(proc) || std::isnan(sr_i) || fabsf(sr_i) < 15) return -1;
    if (sr_i < 0) return Ogniwo::do_pelnej(pojemnosc(), proc, -sr_i);
    const float m = pojemnosc() * proc / 100 / sr_i * 60;
    return m > 30000 ? -1 : (int) m;
  }
  // zmierzona, a zanim się uda - wpisana w ustawieniach
  float pojemnosc() const { return nauka.poznana() ? nauka.z.poj : u.pojemnosc; }
  void nowa_bateria() {
    nauka.od_nowa(u.pojemnosc);
    zmien();
  }
  // wyłączenie, restart i sen
  void koniec() {
    nauka.przed_snem();
    zapisz();
    if (wczytany_p_) wyk_zapisz("bateria", punkt_czas_, wykres, wykres_p);
  }
  int ile_cykli() const { return cykle_ile_; }
  const Cykl &cykl(int i) const {
    const int j = (cykle_nastepny_ - 1 - i + CYKLOW) % CYKLOW;
    return cykle_[j];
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
    wczytaj_cykle_();
    wczytaj_nauke_();
  }
  void zapisz() {
    if (!wl) return;
    zmiana_ = 0;
    if (!std::isnan(proc)) u.proc = proc;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "ust", &u, sizeof(u));
    if (!adc) nvs_set_blob(h, "nauka", &nauka.z, sizeof(nauka.z));
    nvs_commit(h);
    nvs_close(h);
  }
  void zmien() { zmiana_ = 5; }
  // v0.31: wykres na karcie SD, żeby nie ginął po restarcie i uśpieniu
  void zapisz_wykres(time_t teraz) {
    if (!wczytany_ || !wykres || !wykres_p || !pogoda::sd.ok() || teraz < 1600000000) return;
    FILE *f = fopen(plik_wykresu_().c_str(), "wb");
    if (!f) return;
    const NaglWykresu n = {MAGIC_WYKRES, PUNKTOW, (int64_t) (punkt_czas_ ? punkt_czas_ : teraz)};
    fwrite(&n, sizeof(n), 1, f);
    fwrite(wykres, sizeof(int16_t), PUNKTOW, f);
    fwrite(wykres_p, 1, PUNKTOW, f);
    fclose(f);
  }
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
    if (!(adc ? mierz_adc_(ms) : mierz_(ms))) return;
    if (!(v >= vmin)) vmin = v;
    if (!(v <= vmax)) vmax = v;
    if (ost_) {  // zliczanie ładunku
      const float h = (ms - ost_) / 3600000.0f;
      if (!std::isnan(proc) && u.pojemnosc) proc -= i * h / pojemnosc() * 100;
      if (i > 0) u.zuzyte += i * h, u.energia += w * h;
      else u.wladowane -= i * h;
    }
    const float dt = ost_ ? (ms - ost_) / 1000.0f : 1;
    ost_ = ms;
    if (!adc) ucz_(teraz, czas_ok, ms, dt);
    if (czas_ok && !u.od) u.od = teraz;
    if (trzy && ms - opisano_ > 10000) {
      opisano_ = ms;
      ESP_LOGI("bateria", "K1 %.3f V %.1f mA | K2 %.3f V %.1f mA | K3 %.3f V %.1f mA | bateria = K%d", kv[0], ki[0], kv[1], ki[1], kv[2], ki[2], kanal + 1);
    }
    licz_proc_(ms);
    if (ms - zapisano_ > 900000) zapisano_ = ms, zapisz();
    // pierwszy punkt dopiero, gdy znany jest procent (kilka sekund po starcie)
    if (wykres && wykres_p && (punkt_ ? ms - punkt_ >= 600000 : !std::isnan(proc) || ms > 15000)) {
      punkt_ = ms | 1;
      memmove(wykres, wykres + 1, (PUNKTOW - 1) * sizeof(int16_t));
      memmove(wykres_p, wykres_p + 1, PUNKTOW - 1);
      wykres[PUNKTOW - 1] = (int16_t) lroundf(v * 1000);
      wykres_p[PUNKTOW - 1] = std::isnan(proc) ? 0 : (uint8_t) lroundf(proc) + 1;
      punktow++;
      punkt_czas_ = czas_ok ? teraz : 0;
      if (wczytany_) zapisz_wykres(teraz);
      if (wczytany_p_ && punktow % 6 == 0) wyk_zapisz("bateria", punkt_czas_, wykres, wykres_p);
    }
    if (czas_ok && !wczytany_p_ && punkt_) {  // v0.48: z pamięci modułu, także bez karty
      wczytany_p_ = true;
      if (!punkt_czas_) punkt_czas_ = teraz - (ms - punkt_) / 1000;
      if (wyk_wczytaj("bateria", punkt_czas_, wykres, wykres_p)) punktow++;
    }
    if (czas_ok && !wczytany_ && punkt_ && pogoda::sd.ok()) {
      wczytany_ = true;
      if (!punkt_czas_) punkt_czas_ = teraz - (ms - punkt_) / 1000;
      wczytaj_wykres_();
    }
    const bool s = slaba();
    if (s != byla_slaba_ && log && ms > 60000) {
      if (s) log(K_ALARM, esphome::str_sprintf("Slaba bateria: %.0f%% (%.2f V)", proc, v));
      byla_slaba_ = s;
    }
  }

 private:
  // pomiar z INA219 / INA3221; false = w tej sekundzie nic nowego
  bool mierz_(uint32_t ms) {
    if (!adres) {
      if (szukano_ && ms - szukano_ < 10000) return false;
      szukano_ = ms | 1;
      szukaj_();
      return false;  // pierwszy pomiar dopiero za sekundę (średnia ze 128 próbek trwa ok. 140 ms)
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
      if (++bledy_ < 5) return false;
      if (log) log(K_UWAGA, std::string(TL("Bateria: ")) + uklad() + TL(" przestal odpowiadac"));
      adres = 0;
      v = i = w = proc = sr_i = NAN;
      ost_ = 0;
      return false;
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
    return true;
  }
  // Pomiar z dzielnika na ADC. Prądu nie znamy, więc ładowarkę poznajemy po napięciu (jak w Radiu 3,5"):
  // przy ładowaniu rośnie, a na płytce jest o ok. 0,37 V wyższe niż na samym ogniwie.
  bool mierz_adc_(uint32_t ms) {
    const float x = surowe * mnoznik();
    if (std::isnan(x) || x < 2.5f) {  // brak baterii
      adres = 0;
      v = i = w = proc = sr_i = NAN;
      probek_ = 0;
      ladowarka = false;
      return false;
    }
    if (!adres) {
      adres = 1;
      if (!wykres) wykres = (int16_t *) calloc(PUNKTOW, sizeof(int16_t));
      if (!wykres_p) wykres_p = (uint8_t *) calloc(PUNKTOW, 1);
      if (log) log(K_OK, esphome::str_sprintf("Bateria: %.2f V", x));
    }
    if (!probek_ || ms - probka_ms_ >= 30000) {  // okno 5 minut
      probka_ms_ = ms;
      if (probek_ && x < probki_[probek_ - 1] - 0.06f) {  // nagły spadek: ładowarka odłączona
        ladowarka = false;
        probek_ = 0;
        cisza_ = 4;
      }
      if (cisza_ && cisza_--) {
        probek_ = 0;  // napięcie jeszcze się ustala
      } else if (probek_ == PROBEK) {
        memmove(probki_, probki_ + 1, (PROBEK - 1) * sizeof(float));
        probek_--;
      }
      probki_[probek_++] = x;
      const float wzrost = x - *std::min_element(probki_, probki_ + probek_);
      if (wzrost >= 0.10f || (probek_ == PROBEK && wzrost >= 0.05f)) ladowarka = true;
    }
    if (x > 4.3f) ladowarka = true;  // samo ogniwo nigdy tyle nie ma
    v = ladowarka ? x - 0.37f : x;
    i = w = sr_i = 0;
    return true;
  }
  static const int PROBEK = 10;
  float probki_[PROBEK] = {};
  int probek_ = 0, cisza_ = 0;
  uint32_t probka_ms_ = 0;
  static const uint32_t MAGIC_CYKLE = 0x42415443;  // "BATC"
  struct CyklNvs {
    uint32_t magic;
    uint8_t ile, nastepny;
    Cykl cykle[CYKLOW];
  };
  Cykl cykle_[CYKLOW] = {};
  int cykle_ile_ = 0, cykle_nastepny_ = 0;
  static const uint32_t MAGIC = 0x42415431;  // "BAT1"
  static const uint32_t MAGIC_WYKRES = 0x42415757;
  struct NaglWykresu {
    uint32_t magic, ile;
    int64_t czas;  // czas ostatniego punktu
  };
  time_t punkt_czas_ = 0;
  bool wczytany_ = false, wczytany_p_ = false;  // z karty SD, z pamięci modułu
  bool pelna_ = false, czas_znany_ = false;
  void ucz_(time_t teraz, bool czas_ok, uint32_t ms, float dt) {
    if (czas_ok && !czas_znany_) {  // czas snu albo wyłączenia liczymy, gdy znana jest godzina
      czas_znany_ = true;
      const float dziala = ms / 1000.0f;
      const float spal = bat_sen_od > 1600000000 && teraz > (time_t) bat_sen_od ? std::max(0.0f, teraz - (time_t) bat_sen_od - dziala) : 0;
      const float ma = bat_pobor.n[3] ? std::max(0.0f, bat_pobor.ma[3]) : 0;
      nauka.po_starcie(teraz, dziala, spal, ma);
      if (spal > 0) u.zuzyte += ma * spal / 3600;
      bat_sen_od = 0;
    }
    nauka.krok(czas_ok ? teraz : 0, dt, v, ogniw(), i, sr_i, proc, pelna_);
  }
  void wczytaj_nauke_() {
    size_t rozm = sizeof(nauka.z);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READONLY, &h) == ESP_OK) {
      if (nvs_get_blob(h, "nauka", &nauka.z, &rozm) != ESP_OK || rozm != sizeof(nauka.z)) nauka.z = {};
      nvs_close(h);
    }
    nauka.wczytany(u.pojemnosc);
    nauka.cykl = [this](const Cykl &c) { dodaj_cykl_(c); };
    nauka.zmierzona = [this](float p, float s) {
      zmien();
      if (log) log(K_OK, esphome::str_sprintf("Bateria: zmierzona pojemnosc %.0f mAh, srednia %.0f mAh", p, s));
    };
    nauka.ladowarka = [this](float, float) { ladowarka_nowa = true; };
  }
  static std::string plik_wykresu_() { return std::string(pogoda::SD_KATALOG) + "/wykres.bin"; }
  // starsze punkty z karty, przesunięte o czas, jaki minął; punkty zebrane po starcie zostają
  void wczytaj_wykres_() {
    FILE *f = fopen(plik_wykresu_().c_str(), "rb");
    if (!f) return;
    NaglWykresu n{};
    int ile = 0;
    if (fread(&n, sizeof(n), 1, f) == 1 && n.magic == MAGIC_WYKRES && n.ile == PUNKTOW && punkt_czas_ >= n.czas) {
      const int64_t o = (punkt_czas_ - n.czas + 300) / 600;
      ile = o < PUNKTOW ? dolacz_(f, wykres, (int) o) : 0;
      if (ile) dolacz_(f, wykres_p, (int) o);
    }
    fclose(f);
    if (ile) punktow++;
    ESP_LOGI("bateria", "Wykres z karty: %d punktow", ile);
  }
  template<typename T> static int dolacz_(FILE *f, T *cel, int o) {
    int ile = 0;
    for (int i = 0; i < PUNKTOW; i++) {
      T x;
      if (fread(&x, sizeof(x), 1, f) != 1) break;
      if (i >= o && x && !cel[i - o]) cel[i - o] = x, ile++;
    }
    return ile;
  }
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
  // skończony cykl: do pamięci modułu (10 ostatnich) i na kartę SD (wszystkie)
  void dodaj_cykl_(const Cykl &c) {
    cykle_[cykle_nastepny_] = c;
    cykle_nastepny_ = (cykle_nastepny_ + 1) % CYKLOW;
    cykle_ile_ = std::min(CYKLOW, cykle_ile_ + 1);
    zapisz_cykle_();
    if (!pogoda::sd.ok()) return;
    char d[24];
    const time_t s = c.start;
    struct tm a;
    localtime_r(&s, &a);
    strftime(d, sizeof(d), "%Y-%m-%d %H:%M:%S", &a);
    std::string l = esphome::str_sprintf(";%s;%.1f;%.0f;%d;%d;%.0f;%.0f;%.3f;%.3f;%.3f;%.0f\n", c.tryb == 1 ? "ladowanie" : "praca", c.sek / 60.0f, c.mah,
                                         c.proc_od ? c.proc_od - 1 : -1, c.proc_do ? c.proc_do - 1 : -1, c.sr_i, c.max_i, c.sr_v, c.min_v, c.max_v,
                                         nauka.poznana() ? nauka.z.poj : 0);
    for (char &z : l) if (z == '.') z = ',';
    pogoda::sd.dopisz(std::string(pogoda::SD_KATALOG) + "/bateria-cykle.csv", d + l,
                      "start;co;minut;mAh;od_procent;do_procent;sredni_mA;najwiecej_mA;srednie_V;min_V;max_V;zmierzona_pojemnosc_mAh\n");
  }
  void wczytaj_cykle_() {
    CyklNvs x{};
    size_t rozm = sizeof(x);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READONLY, &h) != ESP_OK) return;
    const bool ok = nvs_get_blob(h, "cykle", &x, &rozm) == ESP_OK && rozm == sizeof(x) &&
                    x.magic == MAGIC_CYKLE && x.ile <= CYKLOW && x.nastepny < CYKLOW;
    nvs_close(h);
    if (!ok) return;
    // v0.48: wpisy krótsze niż 5 minut (chwilowe podłączenia ładowarki) znikają
    cykle_ile_ = cykle_nastepny_ = 0;
    for (int i = x.ile; i > 0; i--) {
      const Cykl &c = x.cykle[(x.nastepny - i + CYKLOW) % CYKLOW];
      if (c.sek < Ogniwo::NAJKROTSZY_S) continue;
      cykle_[cykle_nastepny_] = c;
      cykle_nastepny_ = (cykle_nastepny_ + 1) % CYKLOW;
      cykle_ile_++;
    }
  }
  void zapisz_cykle_() {
    CyklNvs x{};
    x.magic = MAGIC_CYKLE;
    x.ile = cykle_ile_;
    x.nastepny = cykle_nastepny_;
    memcpy(x.cykle, cykle_, sizeof(cykle_));
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "cykle", &x, sizeof(x));
    nvs_commit(h);
    nvs_close(h);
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
    if (!wykres_p) wykres_p = (uint8_t *) calloc(PUNKTOW, 1);
    if (log) log(K_OK, esphome::str_sprintf("Bateria: %s 0x%02X (SDA IO%d, SCL IO%d)", uklad(), x, d, c));
    ost_ = 0;
  }
  // Stan ogniwa: podczas ładowania napięcie jest podniesione, więc procent rośnie głównie o wpuszczone
  // mAh (licznik w tick). Przy pracy z baterii i w spoczynku powoli zbliża się do stanu z napięcia
  // (krzywa Li-Ion z poprawką na spadek przy poborze prądu), ale dopiero 10 minut po ładowaniu.
  void licz_proc_(uint32_t ms) {
    const int n = ogniw();
    if (!n) {
      proc = NAN;
      return;
    }
    // napięcie bez obciążenia, z oporem i krzywą tego ogniwa; na płytce bez pomiaru prądu zwykłe napięcie
    const float x = adc || std::isnan(nauka.spoczynkowe()) ? v / n : nauka.spoczynkowe();
    const float p = nauka.stan(x);
    pelna_ = false;
    if (sr_i < -15) ladowane_ = ms | 1;
    if (std::isnan(proc)) {
      if (ms < (adc ? 15000 : 5000)) return;
      // po restarcie wraca zapamiętany stan, o ile bateria nie została wymieniona
      proc = u.proc > 0 && fabsf(u.proc - p) < 30 ? u.proc : p;
    } else if (adc) {
      proc += (p - proc) / (ladowarka ? 300 : 60);
    } else if (sr_i < -15) {
      const bool pelna = v / n > 4.15f && -sr_i < u.pojemnosc * 0.05f && -i < u.pojemnosc * 0.05f;  // ładowarka kończy
      pelna_ = pelna;
      if (pelna) proc = 100;
      else {
        // licznik mAh prowadzi, a napięcie (po odjęciu oporu) poprawia tylko dużą pomyłkę
        const float roznica = p - 4 - proc;
        if (nauka.ladowane_s() > 600 && fabsf(roznica) > 12) proc += roznica / 1800;
        proc = std::min(proc, 99.0f);
      }
    } else if (fabsf(sr_i) < 15) {
      // moduł zawsze bierze ponad 100 mA, więc zerowy prąd baterii = działa z ładowarki,
      // a skoro ta już nie ładuje i napięcie jest wysokie - bateria jest pełna
      if (v / n > 4.05f && fabsf(i) < 30) proc = 100, pelna_ = true;
    } else if (!ladowane_ || ms - ladowane_ > 600000) {
      proc += (p - proc) / (x < 3.4f && p < proc ? 60 : nauka.poznana() ? 2400 : 1200);  // v0.29: pod koniec napięcie spada szybko
    }
    proc = std::min(100.0f, std::max(0.0f, proc));
  }
  uint32_t ladowane_ = 0;
  uint32_t szukano_ = 0, ost_ = 0, punkt_ = 0, zapisano_ = 0, opisano_ = 0;
  int bledy_ = 0, zmiana_ = 0;
  int nisko_ = 0, krytycznie_ = 0, laduje_s_ = 0;
  bool zglosil_brak_ = false, byla_slaba_ = false;
};
inline Bateria bateria;

}  // namespace kolaj
