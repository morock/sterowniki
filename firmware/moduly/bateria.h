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

#include "miekkie_i2c.h"
#include "oszczedzanie.h"
#include "ogniwo.h"
#include "trwaly.h"
#include "pobor.h"

namespace kolaj {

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
  uint8_t test;               // v0.54: krótki sen na końcu pełnego testu poboru (pobor.h)
  #ifdef Z_LICZNIK
  float bocz;                 // v0.86: poprawka prądu na inny bocznik, 0 = zwykły 0,1 oma
  #endif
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
  if (bat_sen.test) return (bat_sen.test == 2 ? PelnyTest::ZEWN_GLEBOKI_S : PelnyTest::SEN_S) * 1000000ULL;  // 2 = mierzy inny moduł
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
#if defined(PLYTKA35R) || defined(Z_LICZNIK)
#define POBOR_ZEWN  // v0.86: test poboru, gdy prąd mierzy inny moduł
#endif
#define PELNY_POBOR  // v0.54: pełny test poboru; INA jest tylko na płytkach z tym układem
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

inline float sen_bocz() {
  #ifdef Z_LICZNIK
  return bat_sen.bocz > 0 ? bat_sen.bocz : 1;
  #else
  return 1;
  #endif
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
  if (bat_sen.test) {  // koniec pełnego testu poboru: zwykły start, wynik dopisze kociol.yaml
    bat_sen.prad = !ok || powod == ESP_SLEEP_WAKEUP_EXT0 ? NAN : (int16_t) b * (bat_sen.trzy ? 0.05f : 0.1f) * (bat_sen.odwrotnie ? -1 : 1) * sen_bocz();
    return bat_sen.spi = 0, false;
  }
  if (!ok) return bat_sen.oszcz;  // bez pomiaru normalny start, a przy zwykłym oszczędzaniu dalszy sen
  bat_sen.nap = (bat_sen.trzy ? (int16_t) a * 0.001f : (a >> 3) * 0.004f) * bat_sen.mnoznik;
  bat_sen.prad = (int16_t) b * (bat_sen.trzy ? 0.05f : 0.1f) * (bat_sen.odwrotnie ? -1 : 1) * sen_bocz();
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
  bool (*wspolny)(int io) = nullptr;  // pin zajęty przez inny układ I2C (BMP280), więc miernik może być obok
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
  WykDni wykres{"bateria", true};   // 30 dni co 10 minut: a = mV, b = % + 1; 0 = brak
  std::function<void(Kat, const std::string &)> log;

  bool jest() const { return adres && !std::isnan(v); }
  // v0.86: każdy kanał może mierzyć inne urządzenie zamiast baterii modułu i mieć inny bocznik
  #ifdef Z_LICZNIK
  struct Kanaly {
    uint8_t wersja, urz[3];
    float bocz[3];  // mOhm
  } kan{1, {0, 0, 0}, {100, 100, 100}};
  bool urz(int k) const { return kan.urz[k] != 0; }
  float boc(int k) const { return 100 / kan.bocz[k]; }
  bool ustaw_kanal(int k, bool inne, float mohm) {
    if (k < 0 || k > 2 || !(mohm >= 1 && mohm <= 1000)) return false;
    if (kan.urz[k] != inne) {
      v = i = w = proc = sr_i = vmin = vmax = NAN;
      ost_ = 0;
      test.etap = -1;
    }
    kan.urz[k] = inne, kan.bocz[k] = mohm;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READWRITE, &h) != ESP_OK) return true;
    nvs_set_blob(h, "kan", &kan, sizeof(kan));
    nvs_commit(h);
    nvs_close(h);
    return true;
  }
  // świeży odczyt kanału; inne urządzenie: prąd zawsze dodatni, bo zamienione VIN+ i VIN- nic nie zmieniają
  bool odczyt(int k, uint32_t ms, float &ma, float &volt) const {
    if (!miernik() || k < 0 || k > (trzy ? 2 : 0) || ms - pomiar_ms_ > 3000) return false;
    ma = urz(k) ? fabsf(ki[k]) : ki[k] * (u.odwrotnie ? -1 : 1);
    volt = kv[k];
    return !std::isnan(ma) && !std::isnan(volt);
  }
  #else
  static constexpr bool urz(int) { return false; }
  static constexpr float boc(int) { return 1; }
  #endif
  // układ INA odpowiada, nawet gdy żaden kanał nie jest baterią tego modułu
  #ifdef Z_LICZNIK
  bool miernik() const { return adres && !adc && pomiar_ms_; }
  #else
  bool miernik() const { return jest() && !adc; }
  #endif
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
    #ifdef Z_LICZNIK
    bat_sen.bocz = boc(kanal);
    #endif
    bat_sen_od = ::time(nullptr);
    if (!trzy || !adres) return;
    MiekkieI2C m(sda, scl);
    m.pisz(adres, 0, 0x7F27);
  }
#ifdef PELNY_POBOR
  // prąd w tej chwili, mA; NAN = miernik nie odpowiada
  float prad_teraz() {
    uint16_t b = 0;
    MiekkieI2C m(sda, scl);
    if (!adres || !m.czytaj(adres, trzy ? 1 + 2 * kanal : 1, b)) return NAN;
    return (int16_t) b * (trzy ? 0.05f : 0.1f) * (u.odwrotnie ? -1 : 1) * boc(kanal);
  }
  // Lekki sen (Wi-Fi już wyłączone): miernik trzyma średnią ze snu, czytamy ją zaraz po obudzeniu.
  float lekki_sen() {
    if (trzy) {
      MiekkieI2C m(sda, scl);
      m.pisz(adres, 0, 0x7F27);  // średnia z ok. 7 s
    }
    gpio_hold_en(SEN_PODSWIETLENIE);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_sleep_enable_timer_wakeup((trzy ? 16 : 3) * 1000000ULL);
    const bool ok = esp_light_sleep_start() == ESP_OK;
    const float x = ok ? prad_teraz() : NAN;
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    gpio_hold_dis(SEN_PODSWIETLENIE);
    if (trzy) {
      MiekkieI2C m(sda, scl);
      m.pisz(adres, 0, 0x7727);  // jak w szukaj_()
    }
    return x;
  }
#endif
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
    wykres.zapisz();
  }
  int ile_cykli() const { return cykle_ile_; }
  const Cykl &cykl(int i) const {
    const int j = (cykle_nastepny_ - 1 - i + CYKLOW) % CYKLOW;
    return cykle_[j];
  }

  // v0.25: miejsce zapisane przez szukanie urządzeń - bez szukania
  void ustal(int d, int c, uint8_t x, bool t3) {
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
    #ifdef Z_LICZNIK
    if (pogoda::pamiec.otworz("kolaj_bat", NVS_READONLY, &h) == ESP_OK) {
      Kanaly x;
      rozm = sizeof(x);
      ok = nvs_get_blob(h, "kan", &x, &rozm) == ESP_OK && rozm == sizeof(x) && x.wersja == 1;
      for (float b : x.bocz) ok = ok && b >= 1 && b <= 1000;
      if (ok) kan = x;
      nvs_close(h);
    }
    #endif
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
    #ifdef POKAZ_WWW
    return;  // emulator: wartości wpisuje narzedzia/pokaz_www
    #endif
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
    licz_proc_(ms);
    if (ms - zapisano_ > 900000) zapisano_ = ms, zapisz();
    // pierwszy punkt dopiero, gdy znany jest procent (kilka sekund po starcie)
    if (czas_ok) wykres.ustal(teraz, ms);
    if (punkt_ ? ms - punkt_ >= 600000 : !std::isnan(proc) || ms > 15000) {
      punkt_ = ms | 1;
      wykres.dodaj((int16_t) lroundf(v * 1000), std::isnan(proc) ? 0 : (uint8_t) lroundf(proc) + 1, teraz, ms);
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
          if (!ile_ogniw(kv[kanal]) || urz(kanal))
            for (int k = 0; k < 3; k++)
              if (ile_ogniw(kv[k]) && !urz(k)) {
                kanal = k;
                v = i = w = proc = sr_i = vmin = vmax = NAN;
                ost_ = 0;
                break;
              }
          a = n[kanal];
          for (int k = 0; k < 3 && ok; k++) {
            uint16_t s = 0;
            ok = m.czytaj(adres, 1 + 2 * k, s);
            ki[k] = (int16_t) s * 0.05f * boc(k);  // 40 uV na krok, wynik od bitu 3, bocznik 0,1 oma
            if (k == kanal) b = s;
          }
        }
      } else {
        ok = m.czytaj(adres, 2, a) && m.czytaj(adres, 1, b);
        #ifdef Z_LICZNIK
        if (ok) kv[0] = (a >> 3) * 0.004f, ki[0] = (int16_t) b * 0.1f * boc(0);
        #endif
      }
    }
    if (!ok) {
      if (++bledy_ < 5) return false;
      if (log) log(K_UWAGA, std::string(TL("Bateria: ")) + uklad() + TL(" przestal odpowiadac"));
      adres = 0;
      #ifdef Z_LICZNIK
      pomiar_ms_ = 0;
      #endif
      v = i = w = proc = sr_i = NAN;
      ost_ = 0;
      return false;
    }
    bledy_ = 0;
    #ifdef Z_LICZNIK
    pomiar_ms_ = ms | 1;
    #endif
    if (trzy && ms - opisano_ > 10000) {
      opisano_ = ms;
      ESP_LOGI("bateria", "K1 %.3f V %.1f mA | K2 %.3f V %.1f mA | K3 %.3f V %.1f mA | bateria = K%d", kv[0], ki[0], kv[1], ki[1], kv[2], ki[2], urz(kanal) ? 0 : kanal + 1);
    }
    if (urz(kanal)) return v = i = w = proc = sr_i = NAN, ost_ = 0, false;  // żaden kanał nie jest baterią tego modułu
    v = (trzy ? kv[kanal] : (a >> 3) * 0.004f) * mnoznik();
    // na 0,1 oma: INA219 10 uV = 0,1 mA; INA3221 40 uV = 0,4 mA, wynik od bitu 3
    i = (int16_t) b * (trzy ? 0.05f : 0.1f) * (u.odwrotnie ? -1 : 1) * boc(kanal);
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
  #ifdef Z_LICZNIK
  uint32_t pomiar_ms_ = 0;  // ostatni dobry odczyt INA
  #endif
  bool byl_ = false;  // sda, scl = miejsce, w którym miernik już odpowiadał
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
  // pin złącza czujników wolny dla miernika (albo jego własny sprzed zgubienia)
  bool wolny_(int io) const {
    for (int p = 0; p < 2; p++)
      if (pogoda::czujniki.io(p) == io)
        return !pogoda::czujniki.nasluch(p) && pogoda::czujniki.tryb(p) == pogoda::PIN_SZUKAM &&
               (!pogoda::czujniki.zajety(p) || (byl_ && (sda == io || scl == io)) || (wspolny && wspolny(io)));
    return true;
  }
  bool szukaj_() {
    // SCL na zwykłym pinie (z pliku albo zapisu), a potem na drugim możliwym (IO22 <-> IO19):
    // przełożony przewód znajduje się sam. Drugi pin tylko, gdy nie pracuje na nim czujnik.
    const int inny = pin_scl == 22 ? 19 : 22;
    if (para_(23, pin_scl) || para_(pin_scl, 23)) return true;
    if (wolny_(inny) && (para_(23, inny) || para_(inny, 23))) return true;
    // v0.85: cały miernik na złączu czujników CN1 (IO27 i IO22), w obu kolejnościach
    const int a = pogoda::czujniki.io(1), b = pogoda::czujniki.io(0);
    if (a > 0 && b > 0 && wolny_(a) && wolny_(b) && (para_(a, b) || para_(b, a))) return true;
    if (!zglosil_brak_) ESP_LOGW("bateria", "INA219 / INA3221 nie odpowiada (SCL IO%d)", pin_scl);
    zglosil_brak_ = true;
    return false;
  }
  bool para_(int d, int c) {
    static const uint8_t A[4] = {0x40, 0x41, 0x44, 0x45};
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
    if (d == 23 || c == 23) pin_scl = d == 23 ? c : d;  // para na CN1 nie zmienia zwykłego miejsca
    byl_ = true;
    bledy_ = 0;
    for (int p = 0; p < 2; p++)  // pin czujnika zajęty przez miernik nie szuka już DHT / DS
      if (pogoda::czujniki.io(p) == d || pogoda::czujniki.io(p) == c) pogoda::czujniki.zajmij(p);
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
