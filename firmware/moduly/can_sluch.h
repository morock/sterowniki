#pragma once
// =====================================================================
//  Nasłuch szyny CAN (v0.89) przez moduł SN65HVD230 / VP230. Tylko z Z_CAN (can.yaml).
//  CRX -> IO35 (złącze P3), CTX -> 3,3 V, 3V3, GND. Moduł NIGDY nie nadaje: sterownik pracuje w trybie samego słuchania
//  (bez potwierdzeń ramek) i nie ma przydzielonego pinu nadawania.
//  Prędkość szyny znajduje sam. Zapis: /sd/pomiary/can-0001.log (format candump) i can-0001.txt ze znacznikami.
// =====================================================================
#ifdef Z_CAN
#include <algorithm>
#include <sys/stat.h>
#include <unistd.h>
#include "driver/gpio.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "can_dane.h"
#include "czujniki.h"
#include "licznik_we.h"
#include "wejscia.h"

namespace kolaj {

class CanSluch {
 public:
  static const int PIN = 35;
  static const uint32_t PLIK_MAX = 40u << 20;
  struct Ust {
    uint8_t wersja = 1, wl = 0, zmiany = 0, sam = 0;  // wl = słuchaj po starcie, zmiany = zapis tylko zmian, sam = zapis od razu
    uint32_t predkosc = 0, plik = 0;                  // ostatnia dobra prędkość, numer ostatniego pliku
  } u;
  CanTabela *t = nullptr;  // nie zwalniana: czyta ją też strona /can
  std::atomic<int> polecenie{0};  // ze strony: 1 = zapis start / stop, 2 = znacznik
  uint32_t na_s = 0, w_pliku = 0;
  int znacznik = 0;
  const char *blad = nullptr;

  bool wl() const { return dziala_; }
  bool jest() const { return pewna_; }  // prędkość znana, ramki dochodzą
  bool zapisuje() const { return f_ != nullptr; }
  uint32_t predkosc() const { return PR[pr_]; }
  uint32_t zgubione() const { return k_.zgubione; }
  bool bledy() const { return cos_; }
  std::string plik() const { return nazwa_(".log"); }
  uint32_t plik_kb() const { return bajtow_ / 1024; }

  void start() {
    nvs_handle_t h;
    size_t r = sizeof(u);
    if (pogoda::pamiec.otworz("kolaj_can", NVS_READONLY, &h) == ESP_OK) {
      if (nvs_get_blob(h, "ust", &u, &r) != ESP_OK || r != sizeof(u) || u.wersja != 1) u = {};
      nvs_close(h);
    }
  }
  void przelacz() {
    if (dziala_) wylacz_();
    else wlacz_();
    u.wl = dziala_;
    zapisz_();
  }
  void zmiany() { u.zmiany = !u.zmiany, zapisz_(); }
  void sam() { u.sam = !u.sam, zapisz_(); }
  void czysc() {
    if (t) t->czysc();
    na_s = 0, ost_razem_ = 0;
  }
  void zapis() {
    if (f_) return zamknij_();
    if (!dziala_) wlacz_();
    if (dziala_) otworz_();
  }
  void postaw_znacznik() {
    if (!f_) return;
    znacznik++;
    if (FILE *g = fopen(nazwa_(".txt", true).c_str(), "a")) {
      const uint64_t us = czas_(esphome::micros());
      fprintf(g, "(%010lu.%06lu) %s %d\n", (unsigned long) (us / 1000000), (unsigned long) (us % 1000000), TL("znacznik"), znacznik);
      fclose(g);
    }
  }
  // co 100 ms z pętli głównej; teraz = czas zegara albo 0
  void tick(uint32_t ms, time_t teraz) {
    #ifdef POKAZ_WWW
    return;
    #endif
    if (!byl_start_ && ms > 12000) {
      byl_start_ = true;
      if (u.wl) wlacz_(), sam_ = u.sam;
    }
    if (const int p = polecenie.exchange(0)) p == 1 ? zapis() : postaw_znacznik();
    if (!dziala_) return;
    const uint32_t us = esphome::micros();
    if (us < ost_us_) wyzej_ += 1ull << 32;
    ost_us_ = us;
    if (teraz && !epoka_) epoka_ = (uint64_t) teraz * 1000000 - (wyzej_ + us);
    CanRamka r;
    bool dobrze = true;
    for (int i = 0; i < (int) k_.ile && k_.wez(r); i++) {
      const bool inna = t->dodaj(r);
      if (!f_ || (u.zmiany && !inna)) continue;
      ile_b_ += can_wiersz(buf_ + ile_b_, ROZM - ile_b_, czas_(r.us), r);
      w_pliku++;
      if (ile_b_ > ROZM - 60) dobrze &= wypchnij_();
    }
    if (f_ && ms - zrzut_ > 3000) {
      zrzut_ = ms;
      dobrze &= wypchnij_() && fflush(f_) == 0 && fsync(fileno(f_)) == 0;
    }
    if (f_ && (!dobrze || !pogoda::sd.ok())) zamknij_(), blad = "Karta SD: zapis przerwany";
    if (f_ && bajtow_ > PLIK_MAX) zamknij_(), otworz_();
    if (ms - sek_ >= 1000) {
      sek_ = ms;
      na_s = t->razem - ost_razem_, ost_razem_ = t->razem;
      t->sekunda();
      if (na_s) ost_ramka_ = ms;
      if (pewna_ && sam_ && !f_) sam_ = false, otworz_();
    }
    // szukanie prędkości: kilka poprawnych ramek (z sumą kontrolną) wystarczy
    if (!pewna_) {
      if (t->razem >= 5) {
        pewna_ = true, blad = nullptr, ost_ramka_ = ms;
        if (u.predkosc != predkosc()) u.predkosc = predkosc(), zapisz_();
        koc.log(pogoda::K_OK, esphome::str_sprintf("CAN: %.1f kbit/s", predkosc() / 1000.0f));
      } else if (ms - od_ > 900) {
        twai_node_status_t s;
        twai_node_record_t x{};
        if (n_ && twai_node_get_info(n_, &s, &x) == ESP_OK && x.bus_err_num) cos_teraz_ = true;
        wezel_koniec_();
        if (++pr_ == PREDKOSCI) pr_ = 0, cos_ = cos_teraz_, cos_teraz_ = false, runda++;
        wezel_();
      }
    } else if (ms - ost_ramka_ > 15000) {  // auto zgasło albo odłączony przewód
      pewna_ = false, t->razem = ost_razem_ = 0, od_ = ms;
    }
  }
  int runda = 0;  // ile razy sprawdzono wszystkie prędkości bez wyniku
  void koniec() {
    if (f_) zamknij_();
  }
  std::string stan() const {
    if (!dziala_) return blad ? TL(blad) : TL("Wylaczony. Modul tylko slucha, nic nie nadaje.");
    if (pewna_) return esphome::str_sprintf("%.1f kbit/s, %u ramek/s, numerow %d", predkosc() / 1000.0f, (unsigned) na_s, t->n) + (zgubione() ? esphome::str_sprintf(", zgubione %u", (unsigned) zgubione()) : std::string(""));
    if (!runda) return TL("Szukam predkosci szyny...");
    return cos_ ? TL("Cos slychac, ale bez poprawnych ramek: zamien CAN H z CAN L") : gpio_get_level((gpio_num_t) PIN) ? TL("Cisza: wlacz zaplon, sprawdz CAN H i CAN L") : TL("IO35 stale niski: sprawdz 3.3V, CRX i CTX");
  }

  #ifdef POKAZ_WWW
  void udawaj() {
    if (!t) t = new CanTabela;
    static const uint32_t ID[9] = {0x1A0, 0x280, 0x288, 0x320, 0x420, 0x480, 0x4A0, 0x50, 0x5A0};
    for (int k = 0; k < 3; k++)
      for (int i = 0; i < 9; i++) t->dodaj({0, ID[i], 8, {(uint8_t) (i * 17), 0x49, (uint8_t) (0x20 + k * i), 0x0E, (uint8_t) i, 0, (uint8_t) (k * 7), 0xFF}});
    for (int i = 0; i < 9; i++) t->w[i].hz = i % 3 ? 100 : 50;
    dziala_ = pewna_ = true, na_s = 742, pr_ = 0;
  }
  #endif

 private:
  static const int PREDKOSCI = 9;
  static constexpr uint32_t PR[PREDKOSCI] = {500000, 100000, 125000, 250000, 62500, 83333, 50000, 1000000, 33333};
  static const int ROZM = 2048;
  static bool odebral_(twai_node_handle_t n, const twai_rx_done_event_data_t *, void *ja) {
    CanRamka r{};
    twai_frame_t x{};
    x.buffer = r.d, x.buffer_len = 8;
    if (twai_node_receive_from_isr(n, &x) != ESP_OK) return false;
    r.us = (uint32_t) esp_timer_get_time();
    r.id = x.header.id | (x.header.ide ? CAN_EXT : 0) | (x.header.rtr ? CAN_RTR : 0);
    r.dl = x.header.dlc > 8 ? 8 : x.header.dlc;
    ((CanSluch *) ja)->k_.wloz(r);
    return false;
  }
  bool wezel_() {
    twai_onchip_node_config_t c{};
    c.io_cfg.tx = c.io_cfg.quanta_clk_out = c.io_cfg.bus_off_indicator = GPIO_NUM_NC;  // bez pinu nadawania
    c.io_cfg.rx = (gpio_num_t) PIN;
    c.bit_timing.bitrate = PR[pr_];
    c.tx_queue_depth = 1;
    c.flags.enable_listen_only = true;
    twai_event_callbacks_t f{};
    f.on_rx_done = odebral_;
    od_ = esphome::millis();
    if (twai_new_node_onchip(&c, &n_) != ESP_OK) return n_ = nullptr, false;
    if (twai_node_register_event_callbacks(n_, &f, this) == ESP_OK && twai_node_enable(n_) == ESP_OK) return true;
    twai_node_delete(n_);
    return n_ = nullptr, false;
  }
  void wezel_koniec_() {
    if (!n_) return;
    twai_node_disable(n_);
    twai_node_delete(n_);
    n_ = nullptr;
  }
  void wlacz_() {
    if (dziala_) return;
    blad = nullptr;
    if (pogoda::io35_gps) return void(blad = "IO35 zajmuje GPS: zmien mu pin");
    for (int i = 0; i < LICZNIKOW; i++)
      if (liczniki[i].wl() && liczniki[i].u.zrodlo == LZ_IO35) return void(blad = "IO35 zajmuje licznik: zmien mu wejscie");
    for (int w : wejscia.wejscie)
      if (w == WEJ_IO35) return void(blad = "IO35 zajmuje wejscie kotla");
    if (!t) t = new (std::nothrow) CanTabela;
    for (k_.ile = 1024; k_.ile >= 256; k_.ile /= 2)  // 1 s przy ok. 1000 ramek/s; zostaje zapas na Wi-Fi i https
      if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) > k_.ile * sizeof(CanRamka) + 20000 &&
          (k_.w = (CanRamka *) heap_caps_malloc(k_.ile * sizeof(CanRamka), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)))
        break;
    if (!t || !k_.w) return void(blad = "Za malo wolnej pamieci");
    k_.pisz = k_.czyt = k_.zgubione = 0;
    t->czysc();
    pr_ = 0, runda = 0, cos_ = cos_teraz_ = pewna_ = false, na_s = ost_razem_ = 0;
    for (int i = 0; i < PREDKOSCI; i++)
      if (PR[i] == u.predkosc) pr_ = i;
    dziala_ = true;
    wezel_();
  }
  void wylacz_() {
    if (f_) zamknij_();
    wezel_koniec_();
    dziala_ = pewna_ = sam_ = false;
    heap_caps_free(k_.w);
    k_.w = nullptr;
  }
  std::string nazwa_(const char *konc, bool cala = false) const {
    return (cala ? std::string(pogoda::SD_POMIARY) + "/" : std::string("")) + esphome::str_sprintf("can-%04u", (unsigned) u.plik) + konc;
  }
  uint64_t czas_(uint32_t us) const { return epoka_ + (us > ost_us_ && us - ost_us_ > 1u << 31 ? wyzej_ - (1ull << 32) : wyzej_) + us; }
  void otworz_() {
    blad = nullptr;
    if (!pogoda::sd.ok()) return void(blad = "Brak karty SD");
    pogoda::sd.odswiez_miejsce();
    if (pogoda::sd.wolne_mb() < 60) return void(blad = "Malo miejsca na karcie SD");
    mkdir(pogoda::SD_KATALOG, 0775);
    mkdir(pogoda::SD_POMIARY, 0775);
    struct stat st;
    do u.plik++;
    while (stat(nazwa_(".log", true).c_str(), &st) == 0 && u.plik < 9999);
    buf_ = (char *) malloc(ROZM);
    f_ = buf_ ? fopen(nazwa_(".log", true).c_str(), "w") : nullptr;
    if (!f_) return free(buf_), buf_ = nullptr, void(blad = "Karta SD: nie moge utworzyc pliku");
    ile_b_ = 0, bajtow_ = 0, w_pliku = 0, znacznik = 0, zrzut_ = esphome::millis();
    zapisz_();
    koc.log(pogoda::K_OK, TL("CAN: zapis ") + plik());
  }
  bool wypchnij_() {
    const size_t n = ile_b_;
    ile_b_ = 0;
    bajtow_ += n;
    return !n || fwrite(buf_, 1, n, f_) == n;
  }
  void zamknij_() {
    wypchnij_();
    fclose(f_);
    f_ = nullptr;
    free(buf_);
    buf_ = nullptr;
  }
  void zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_can", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "ust", &u, sizeof(u)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }
  CanKolejka k_;
  twai_node_handle_t n_ = nullptr;
  bool dziala_ = false, pewna_ = false, cos_ = false, cos_teraz_ = false, byl_start_ = false, sam_ = false;
  int pr_ = 0, ile_b_ = 0;
  uint32_t od_ = 0, sek_ = 0, ost_razem_ = 0, ost_ramka_ = 0, zrzut_ = 0, bajtow_ = 0, ost_us_ = 0;
  uint64_t epoka_ = 0, wyzej_ = 0;
  FILE *f_ = nullptr;
  char *buf_ = nullptr;
};
inline CanSluch can;

}  // namespace kolaj
#endif
