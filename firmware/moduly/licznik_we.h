#pragma once
// =====================================================================
//  Licznik (v0.84): skąd biorą się impulsy, zapis w pamięci i dane z trasy. Obliczenia: licznik.h
//
//  Szybkie wejścia (przerwania, także wtrysk): IO35 na złączu P3, IO27 i IO22 na CN1, gdy nie ma tam czujnika.
//    IO35 nie ma w ESP32 rezystora podciągającego: ok. 10 k z 3,3 V. Najwyżej 3,3 V, sygnał 12/24 V przez transoptor.
//  Wolne wejście: ekspander PCF8575, odczyt co 13 ms w zadaniu z wejscia.h, więc sygnał musi trwać co najmniej ok. 40 ms.
//  W głębokim śnie licznik nie liczy.
// =====================================================================
#ifdef Z_LICZNIK
#include <vector>
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "nvs.h"
#include "czujniki.h"
#include "bateria.h"
#include "licznik.h"
#include "miernik.h"
#include "pamiec.h"
#include "wejscia.h"
#include "esphome/components/esp32/gpio.h"

namespace kolaj {

class LicWejscia {
 public:
  enum Stan : uint8_t { WE_OK, WE_ZAJETY, WE_EKSPANDER, WE_BURZA, WE_MIERNIK };
  Stan stan[LICZNIKOW] = {};
  LicOdczyt o[LICZNIKOW];
  std::function<void()> start_ekspandera;
  // v0.86: licznik z miernika INA: ostatni odczyt i 4 minuty na mały wykres (pamięć dopiero przy użyciu)
  static const int WYK = 120;
  float ma[LICZNIKOW] = {NAN, NAN}, volt[LICZNIKOW] = {NAN, NAN};
  std::vector<float> wyk[LICZNIKOW];  // co 2 sekundy, wyk_i = następne miejsce
  int wyk_i[LICZNIKOW] = {};
  std::function<void(int, int32_t)> koniec_dnia;  // numer licznika i dzień, który się skończył

  #ifdef POKAZ_WWW
  float hz[LICZNIKOW] = {};
  LicOdczyt zmysl_[LICZNIKOW];
  void udawaj(int i, int p) {
    Licznik &l = liczniki[i];
    l.ustaw_profil(p, 1);
    static const float ILE[LP_ILE] = {0, 1300, 6200, 2100, 21000, 9000, 310, 2400, 8200, 14300, 3, 20, 4300};
    static const float ZB[LP_ILE] = {0, 7000, 60000, 5500, 250000, 0, 0, 0, 0, 0, 0, 0, 10000};
    for (int d = 0; d < 31; d++) l.s.dni[d] = roundf(ILE[p] * (d % 7 == 3 ? 0 : 0.55f + 0.45f * sinf(d * 1.7f + i)));
    l.s.razem = ILE[p] * 210, l.s.od_pelna = l.s.od_zera = ILE[p] * 2.2, l.s.praca_dzis = 11300;
    l.u.zbiornik = ZB[p], l.s.zostalo = ZB[p] * 0.62f, l.u.cena = p == LP_WODA ? 12.5f : p == LP_PRAD ? 1.1f : p == LP_DROGA || p == LP_RECZNY ? 0 : 6.45f, l.s.pelna = 1;
    if (p == LP_POJAZD) l.s.droga_pelna = 182000;
    l.u.skal = p != LP_POJAZD;
    if (p == LP_MIERNIK) l.s.droga = l.s.razem * 0.00405, l.s.droga_pelna = l.s.od_zera * 0.00405, l.s.praca = 126000, l.imin = 94, l.imax = 412, l.u.cena = 1.1f;
    hz[i] = p == LP_RECZNY || p == LP_MIERNIK ? 0 : p == LP_POJAZD ? 30 : 2;
  }
  #endif

  void start() {
    ten_ = this;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_lic", NVS_READONLY, &h) != ESP_OK) return;
    for (int i = 0; i < LICZNIKOW; i++) {
      LicUst u;
      LicStan s;
      size_t r = sizeof(u);
      if (nvs_get_blob(h, i ? "u1" : "u0", &u, &r) != ESP_OK || r != sizeof(u)) continue;
      liczniki[i].u = u;
      if (!liczniki[i].napraw()) continue;
      r = sizeof(s);
      if (nvs_get_blob(h, i ? "s1" : "s0", &s, &r) == ESP_OK && r == sizeof(s) && s.wersja == 1 && std::isfinite(s.razem)) liczniki[i].s = s;
    }
    nvs_close(h);
  }
  void zapisz(int i, bool ust) {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_lic", NVS_READWRITE, &h) != ESP_OK) return;
    if (ust) nvs_set_blob(h, i ? "u1" : "u0", &liczniki[i].u, sizeof(LicUst));
    nvs_set_blob(h, i ? "s1" : "s0", &liczniki[i].s, sizeof(LicStan));
    nvs_commit(h);
    nvs_close(h);
    liczniki[i].zmiana = false;
    zapis_[i] = esphome::millis();
  }
  void koniec() {
    for (int i = 0; i < LICZNIKOW; i++)
      if (liczniki[i].wl() && liczniki[i].zmiana) zapisz(i, false);
  }

  // zmienione ustawienia wejścia
  void przelacz(int i) {
    odepnij_(i);
    liczniki[i].od_nowa();
  }
  static int gpio(int zrodlo) { return zrodlo == LZ_IO35 ? 35 : zrodlo == LZ_IO27 ? 27 : zrodlo == LZ_IO22 ? 22 : -1; }
  // licznik trzyma pin złącza czujników (Podłączenia, szukanie czujników)
  int na_pinie(int io) const {
    for (int i = 0; i < LICZNIKOW; i++)
      if (pin_[i] == io) return i;
    return -1;
  }
  bool ekspander() const {
    for (auto &l : liczniki)
      if (l.wl() && l.u.zrodlo == LZ_EKSP) return true;
    return false;
  }
  // pierwsze źródło, którego nie ma drugi licznik
  static int wolne_zrodlo(int i, int chce) {
    const Licznik &d = liczniki[1 - i];
    return d.wl() && d.u.zrodlo == chce && chce < LZ_EKSP ? (int) LZ_EKSP : chce;
  }

  // co sekundę; dzien = numer dnia albo 0, droga = metry z GPS od startu (NAN = nie ma)
  void tick(uint32_t ms, int32_t dzien, double droga) {
    const float dt = ms_ ? (ms - ms_) / 1000.0f : 0;
    ms_ = ms;
    const double dr = std::isnan(droga) || std::isnan(droga_) ? 0 : droga - droga_;
    droga_ = droga;
    if (ms < 8000) return;  // najpierw niech znajdą się miernik baterii i czujniki
    for (int i = 0; i < LICZNIKOW; i++) {
      Licznik &l = liczniki[i];
      if (!l.wl()) {
        odepnij_(i);
        continue;
      }
      if (l.ina() >= 0) {
        odepnij_(i);
        if (!czytaj_ina_(i, ms)) ma[i] = volt[i] = NAN, stan[i] = WE_MIERNIK;
        if (dzien && l.nowy_dzien(dzien) && koniec_dnia) koniec_dnia(i, dzien - 1);
        l.tick_ina(ma[i], volt[i], dt);
        if (std::isnan(ma[i])) l.na_s = 0;
        parz_[i] = !parz_[i];
        if (wyk[i].empty()) wyk[i].assign(WYK, NAN), wyk_i[i] = 0;
        if (parz_[i]) pol_[i] = ma[i];
        else wyk[i][wyk_i[i]] = std::isnan(pol_[i]) ? ma[i] : std::isnan(ma[i]) ? pol_[i] : (pol_[i] + ma[i]) / 2, wyk_i[i] = (wyk_i[i] + 1) % WYK;
        if (l.zmiana && ms - zapis_[i] > 300000u) zapisz(i, false);
        continue;
      }
      if (!wyk[i].empty()) std::vector<float>().swap(wyk[i]);
      podepnij_(i, ms);
      const int64_t t = esp_timer_get_time();
      portENTER_CRITICAL(&mux_);
      zb_[i].min_us = LIC_FILTR[l.u.filtr];
      zb_[i].przerwa_us = l.u.ac ? 150000 : 0;
      o[i] = zb_[i].odczyt(t);
      portEXIT_CRITICAL(&mux_);
      if (stan[i] == WE_OK && o[i].zbocz - zbocz_[i] > 5000 && pin_[i] >= 0) {  // niepodłączony pin albo silne zakłócenia
        odepnij_(i);
        stan[i] = WE_BURZA, burza_[i] = ms | 1;
      }
      zbocz_[i] = o[i].zbocz;
      #ifdef POKAZ_WWW
      if (hz[i] > 0) {  // emulator: zmyślone impulsy 30 ms
        LicOdczyt &x = zmysl_[i];
        x.imp += (uint32_t) lroundf(hz[i] * dt), x.us = x.us_zamk = x.imp * 30000ULL, x.dlug = 30000, x.okres = (uint32_t) (1e6f / hz[i]), x.ost = t;
        o[i] = x, stan[i] = WE_OK;
      }
      #endif
      if (dzien && l.nowy_dzien(dzien) && koniec_dnia) koniec_dnia(i, dzien - 1);
      l.tick(o[i], dt, t);
      if (l.u.gps && l.paliwo()) {
        const Licznik &d = liczniki[1 - i];
        if (dr > 0) l.dodaj_droge(dr);
        else if (std::isnan(droga) && d.wl() && d.u.jm == LJ_DROGA) l.dodaj_droge(d.s.razem - razem_);
      }
      // w czasie pracy co 5 minut, po zakończeniu od razu, ale nie częściej niż co minutę
      if (l.zmiana && ms - zapis_[i] > (l.na_s > 0 ? 300000u : 60000u)) zapisz(i, false);
    }
    razem_ = liczniki[0].u.jm == LJ_DROGA && liczniki[0].wl() ? liczniki[0].s.razem : liczniki[1].s.razem;
  }

  // z zadania ekspandera (wejscia.h), co ok. 13 ms
  static void ekspander_(uint16_t maska, bool jest) {
    LicWejscia *t = ten_;
    if (!t) return;
    const int64_t c = esp_timer_get_time();
    for (int i = 0; i < LICZNIKOW; i++) {
      if (!t->eksp_[i] || (!jest && t->ost_[i] < 1)) continue;  // zgubiony ekspander kończy trwający sygnał
      const bool akt = jest && ((maska >> liczniki[i].u.wejscie & 1) != 0) == (liczniki[i].u.wysoki != 0);
      if (t->ost_[i] == (int) akt) continue;
      t->ost_[i] = akt;
      portENTER_CRITICAL(&t->mux_);
      t->zb_[i].zbocze(akt, c);
      portEXIT_CRITICAL(&t->mux_);
    }
  }

 private:
  bool czytaj_ina_(int i, uint32_t ms) {
    #ifdef POKAZ_WWW
    const float t = ms / 1000.0f;
    ma[i] = (sinf(t / 9) > 0 ? 340 : 120) + 25 * sinf(t * 2.3f), volt[i] = 4.05f + 0.01f * sinf(t);  // emulator: zmyślony odbiornik
    return true;
    #else
    return bateria.odczyt(liczniki[i].ina(), ms, ma[i], volt[i]);
    #endif
  }
  bool parz_[LICZNIKOW] = {};
  float pol_[LICZNIKOW] = {};
  static void IRAM_ATTR przerwanie_(LicWejscia *t) {  // jedno dla wszystkich pinów
    const int64_t c = esp_timer_get_time();
    portENTER_CRITICAL_ISR(&t->mux_);
    for (int i = 0; i < LICZNIKOW; i++) {
      if (t->pin_[i] < 0) continue;
      const bool akt = (gpio_get_level((gpio_num_t) t->pin_[i]) != 0) == t->wysoki_[i];
      if ((int) akt == t->ost_[i]) continue;
      t->ost_[i] = akt;
      t->zb_[i].zbocze(akt, c);
    }
    portEXIT_CRITICAL_ISR(&t->mux_);
  }
  static int nr_czujnika_(int io) {
    for (int p = 0; p < 2; p++)
      if (pogoda::czujniki.io(p) == io) return p;
    return -1;
  }
  static esphome::esp32::ESP32InternalGPIOPin *obiekt_(int io) {
    static esphome::esp32::ESP32InternalGPIOPin *p[3] = {};
    auto *&x = p[io == 35 ? 0 : io == 27 ? 1 : 2];
    if (!x) {
      x = new esphome::esp32::ESP32InternalGPIOPin();
      x->set_pin((gpio_num_t) io);
      x->set_inverted(false);
      x->set_flags(esphome::gpio::FLAG_INPUT);
    }
    return x;
  }
  void podepnij_(int i, uint32_t ms) {
    const Licznik &l = liczniki[i];
    const int g = gpio(l.u.zrodlo);
    if (l.u.zrodlo == LZ_EKSP) {
      if (!wejscia.uruchomione() && start_ekspandera) {
        start_ekspandera();
        for (int k = 0; k < LICZNIKOW; k++)
          if (pin_[k] == 35) odepnij_(k);  // start ekspandera ustawia IO35 od nowa
      }
      wejscia.po_odczycie = ekspander_;
      eksp_[i] = true;
      stan[i] = wejscia.adres ? WE_OK : WE_EKSPANDER;
      return;
    }
    if (g < 0) return void(stan[i] = WE_OK);
    const int nr = nr_czujnika_(g);
    if (pin_[i] == g) {
      if (nr >= 0 && pogoda::czujniki.nasluch(nr)) odepnij_(i, false);  // ten pin wybrano dla modułu GPS
      return;
    }
    if (stan[i] == WE_BURZA && ms - burza_[i] < 10000) return;
    stan[i] = WE_ZAJETY;
    if (na_pinie(g) >= 0 || (g == 35 && pogoda::io35_gps)) return;
    for (auto &w : wejscia.wejscie)
      if (g == 35 && w == WEJ_IO35) return;  // podajnik, pompa albo zasilanie pieca
    if (nr >= 0) {
      if (bateria.wl && !bateria.adc && (bateria.pin_scl == g || bateria.sda == g || bateria.scl == g)) return;  // miernik baterii
      if (pogoda::czujniki.zajety(nr) || pogoda::czujniki.nasluch(nr) || pogoda::czujniki.tryb(nr) != pogoda::PIN_SZUKAM) return;
      pogoda::czujniki.zajmij(nr);
    }
    gpio_reset_pin((gpio_num_t) g);
    gpio_set_direction((gpio_num_t) g, GPIO_MODE_INPUT);
    gpio_set_pull_mode((gpio_num_t) g, g == 35 ? GPIO_FLOATING : GPIO_PULLUP_ONLY);
    const bool wys = l.u.wysoki != 0;
    portENTER_CRITICAL(&mux_);
    zb_[i].zeruj();
    wysoki_[i] = wys;
    ost_[i] = (gpio_get_level((gpio_num_t) g) != 0) == wys;
    zb_[i].zbocze(ost_[i] != 0, esp_timer_get_time());
    zbocz_[i] = 0;
    pin_[i] = g;
    portEXIT_CRITICAL(&mux_);
    liczniki[i].od_nowa_odczyt();
    obiekt_(g)->attach_interrupt(przerwanie_, this, esphome::gpio::INTERRUPT_ANY_EDGE);
    stan[i] = WE_OK;
  }
  void odepnij_(int i, bool oddaj = true) {
    if (pin_[i] >= 0) {
      const int g = pin_[i];
      obiekt_(g)->detach_interrupt();
      portENTER_CRITICAL(&mux_);
      pin_[i] = -1;
      portEXIT_CRITICAL(&mux_);
      const int nr = nr_czujnika_(g);
      if (nr >= 0 && oddaj) pogoda::czujniki.oddaj(nr);
    }
    if (pin_[i] < 0 && (eksp_[i] || ost_[i] >= 0)) {
      portENTER_CRITICAL(&mux_);
      eksp_[i] = false;
      ost_[i] = -1;
      zb_[i].zeruj();
      portEXIT_CRITICAL(&mux_);
      zbocz_[i] = 0;
      liczniki[i].od_nowa_odczyt();
    }
    stan[i] = WE_OK;
  }

  static inline LicWejscia *ten_ = nullptr;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
  LicZbocza zb_[LICZNIKOW];
  volatile int pin_[LICZNIKOW] = {-1, -1};
  volatile int ost_[LICZNIKOW] = {-1, -1};
  volatile bool eksp_[LICZNIKOW] = {};
  bool wysoki_[LICZNIKOW] = {};
  uint32_t zbocz_[LICZNIKOW] = {}, burza_[LICZNIKOW] = {}, zapis_[LICZNIKOW] = {};
  uint32_t ms_ = 0;
  double droga_ = NAN, razem_ = 0;
};
inline LicWejscia lic_we;

}  // namespace kolaj
#endif
