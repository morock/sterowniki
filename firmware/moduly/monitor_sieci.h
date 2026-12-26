#pragma once
// =====================================================================
//  Monitor sieci Wi-Fi (v0.61): dopóki trwa, moduł nie jest połączony z siecią i na zmianę słucha kanałów 1-13.
//  Każdy nadajnik (BSSID) to jeden wpis: nazwa, zabezpieczenia, kanał, zasięg, kiedy pierwszy i ostatni raz.
//  Tylko to, co routery same ogłaszają; z żadną siecią się nie łączy.
//
//  Karta SD: monitor/sieci-RRRR-MM-DD-GGMM.csv, co 5 minut i na koniec. Gdy lista się zapełni, najdawniej
//  widziane wpisy zostają w pliku na stałe, a z listy znikają (widziane znowu dostają nowy wiersz).
//  Obsługa Wi-Fi w ESPHome jest na ten czas wyłączona, tak jak przy WPS (wps.h).
// =====================================================================
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <new>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace kolaj {

struct MonOdczyt {
  char ssid[33];
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t kanal, auth;
};
struct MonSiec {
  MonOdczyt o;      // z ostatniego odczytu
  int8_t naj;       // najlepszy zasięg
  uint16_t razy;
  uint32_t od, ost;  // czas uniksowy; gdy moduł nie zna godziny: sekundy od startu
};
inline const char *mon_zabezp(uint8_t a) {  // wifi_auth_mode_t
  static const char *const T[] = {"bez hasla", "WEP", "WPA", "WPA2", "WPA/WPA2", "WPA2 firmowa", "WPA3", "WPA2/WPA3", "WAPI", "OWE", "WPA3 firmowa",
                                  "WPA3", "WPA3", "DPP", "WPA3 firmowa", "WPA2/WPA3 firmowa", "WPA firmowa"};
  return a < sizeof(T) / sizeof(T[0]) ? T[a] : "inne";
}
inline std::string mon_czas(uint32_t t, const char *format) {
  char b[24];
  if (t < 1600000000) {
    snprintf(b, sizeof(b), "+%u:%02u:%02u", (unsigned) (t / 3600), (unsigned) (t / 60 % 60), (unsigned) (t % 60));
  } else {
    const time_t c = t;
    struct tm a;
    localtime_r(&c, &a);
    strftime(b, sizeof(b), format, &a);
  }
  return b;
}

class MonitorLogika {
 public:
  static const int MAKS = 120;
  static const uint32_t CO_ZAPIS = 300;  // s
  bool (*dopisz)(const std::string &plik, const std::string &tekst, const char *naglowek) = nullptr;  // KartaSD::dopisz
  bool (*karta)() = nullptr;                                                                          // jest karta w gnieździe
  std::string katalog, plik;
  MonSiec *s = nullptr;
  int ile = 0, razem = 0, pominiete = 0;  // na liste, wszystkich wierszy, nie zmieściły się
  uint32_t start_t = 0, zapis_t = 0;

  bool przygotuj(uint32_t teraz) {
    zwolnij();
    if (!(s = new (std::nothrow) MonSiec[MAKS])) return false;
    start_t = zapis_t = teraz;
    return true;
  }
  void zwolnij() {
    delete[] s;
    s = nullptr;
    ile = razem = pominiete = 0;
    baza_ = 0;
    proba_ = 0;
    plik.clear();
  }
  int bez_hasla() const {
    int n = 0;
    for (int i = 0; i < ile; i++) n += s[i].o.auth == 0;
    return n;
  }
  void widac(const MonOdczyt &o, uint32_t t) {
    if (!s) return;
    for (int i = 0; i < ile; i++) {
      if (memcmp(s[i].o.bssid, o.bssid, 6)) continue;
      const bool nazwa = o.ssid[0];  // ukryta sieć czasem poda nazwę; raz poznana zostaje
      MonOdczyt n = o;
      if (!nazwa) memcpy(n.ssid, s[i].o.ssid, sizeof(n.ssid));
      s[i].o = n;
      s[i].naj = std::max(s[i].naj, o.rssi);
      if (s[i].razy < 65535) s[i].razy++;
      s[i].ost = t;
      return;
    }
    if (ile == MAKS && !zrob_miejsce_(t)) {
      pominiete++;
      return;
    }
    s[ile++] = {o, o.rssi, 1, t, t};
    razem++;
  }
  // zegar ustawiony w trakcie: dotychczasowe wpisy przechodzą na prawdziwą godzinę
  void przesun(uint32_t o_ile) {
    for (int i = 0; i < ile; i++) s[i].od += o_ile, s[i].ost += o_ile;
    start_t += o_ile;
    zapis_t += o_ile;
  }
  bool pora_zapisu(uint32_t t) const { return s && t - zapis_t >= CO_ZAPIS; }
  // wszystkie wpisy z listy do pliku, w miejsce poprzedniego zapisu tej listy
  bool zapisz(uint32_t t) {
    if (!s) return false;
    zapis_t = t;
    if (!ile && !baza_) return true;
    if (!do_konca_()) return false;
    return wiersze_(0, ile);
  }
  static std::string wiersz(const MonSiec &x) {
    std::string n;
    for (const char *p = x.o.ssid; *p; p++) n += *p == ';' ? ',' : *p == '"' ? '\'' : (uint8_t) *p < 32 ? ' ' : *p;
    if (n.empty()) n = "(ukryta)";
    if (strchr("=+-@", n[0])) n.insert(0, "'");  // arkusz nie potraktuje nazwy jako wzoru
    char b[96];
    const uint8_t *m = x.o.bssid;
    snprintf(b, sizeof(b), ";%02X:%02X:%02X:%02X:%02X:%02X;%u;%s;%d;%d;%u\n", m[0], m[1], m[2], m[3], m[4], m[5], x.o.kanal,
             mon_zabezp(x.o.auth), x.naj, x.o.rssi, x.razy);
    return mon_czas(x.od, "%Y-%m-%d %H:%M:%S") + ";" + mon_czas(x.ost, "%Y-%m-%d %H:%M:%S") + ";" + n + b;
  }

 private:
  long baza_ = 0;  // tyle bajtów pliku to wpisy, których nie ma już na liście

  bool nazwij_() {
    if (!karta || !dopisz || !karta()) return false;
    if (!plik.empty()) return true;
    mkdir(katalog.substr(0, katalog.rfind('/')).c_str(), 0775);
    mkdir(katalog.c_str(), 0775);
    struct stat st;
    for (int i = 1; i < 100; i++) {  // cudzego pliku nie nadpisujemy
      std::string p = katalog + "/sieci-" + (start_t < 1600000000 ? std::string("bez-daty") : mon_czas(start_t, "%Y-%m-%d-%H%M"));
      if (i > 1) p += "-" + std::to_string(i);
      p += ".csv";
      if (stat(p.c_str(), &st) == 0) continue;
      plik = p;
      return true;
    }
    return false;
  }
  bool do_konca_() {  // ucina poprzedni zapis bieżącej listy
    if (!nazwij_()) return false;
    struct stat st;
    if (stat(plik.c_str(), &st) != 0) baza_ = 0;  // pierwszy zapis albo inna karta
    else if (st.st_size < baza_) baza_ = st.st_size;
    else if (st.st_size > baza_ && truncate(plik.c_str(), baza_) != 0) return false;
    return true;
  }
  bool wiersze_(int od, int ile_w) {
    for (int i = od; i < od + ile_w;) {
      std::string t;
      t.reserve(1200);
      for (int k = 0; k < 10 && i < od + ile_w; k++) t += wiersz(s[i++]);
      if (!dopisz(plik, t, "\xEF\xBB\xBFpierwszy_raz;ostatni_raz;nazwa;BSSID;kanal;zabezpieczenia;najlepszy_dBm;ostatni_dBm;ile_razy\n")) return false;
    }
    return true;
  }
  bool zrob_miejsce_(uint32_t t) {
    static const int PORCJA = 30;
    std::sort(s, s + ile, [](const MonSiec &a, const MonSiec &b) { return a.ost < b.ost; });
    int n = 0;
    while (n < PORCJA && t - s[n].ost > 60) n++;
    if (!n || (proba_ && t - proba_ < 60)) return false;
    proba_ = t;  // bez karty próba raz na minutę, bo jej szukanie zatrzymuje ekran
    struct stat st;
    if (!do_konca_() || !wiersze_(0, n) || stat(plik.c_str(), &st) != 0) return false;
    baza_ = st.st_size;
    std::move(s + n, s + ile, s);
    ile -= n;
    proba_ = 0;
    zapis_t = t - CO_ZAPIS;  // reszta listy przy najbliższej okazji
    return true;
  }
  uint32_t proba_ = 0;
};

// zapisany plik z monitorowania (v0.63): w pamięci tylko miejsca wierszy, od najsilniejszego sygnału
class MonPlik {
 public:
  static const int MAKS = 400;
  struct Zapis {
    std::string od, ost, nazwa, zabezp;
    int kanal = 0, naj = 0;
  };
  int razem = 0, bez_hasla = 0;
  int ile() const { return (int) w_.size(); }
  bool otworz(const std::string &sciezka, bool spis = true) {
    w_.clear();
    w_.shrink_to_fit();
    razem = bez_hasla = 0;
    sciezka_ = sciezka;
    FILE *f = fopen(sciezka.c_str(), "r");
    if (!f) return false;
    char b[256];
    Zapis z;
    for (long gdzie = 0; fgets(b, sizeof(b), f); gdzie = ftell(f)) {
      if (!rozbierz_(b, z)) continue;  // nagłówek albo urwany wiersz
      razem++;
      bez_hasla += z.zabezp == mon_zabezp(0);
      if (spis && ile() < MAKS) w_.push_back({(uint32_t) gdzie, (int8_t) z.naj});
    }
    fclose(f);
    std::stable_sort(w_.begin(), w_.end(), [](const Miejsce &a, const Miejsce &b) { return a.naj > b.naj; });
    return true;
  }
  // kolejne wiersze od podanego; zwraca, ile się udało
  int czytaj(int od, Zapis *z, int ile_z) const {
    FILE *f = fopen(sciezka_.c_str(), "r");
    if (!f) return 0;
    char b[256];
    int n = 0;
    while (n < ile_z && od + n < ile() && fseek(f, w_[od + n].gdzie, SEEK_SET) == 0 && fgets(b, sizeof(b), f) && rozbierz_(b, z[n])) n++;
    fclose(f);
    return n;
  }
  // "sieci-2026-12-26-0740-2.csv" -> "26.12.2026  07:40 (2)"
  static std::string data(const std::string &plik) {
    int r, m, d, g, nr = 1;
    if (sscanf(plik.c_str(), "sieci-%4d-%2d-%2d-%4d-%d", &r, &m, &d, &g, &nr) < 4) return plik.substr(0, plik.rfind('.'));
    char b[40];
    snprintf(b, sizeof(b), nr > 1 ? "%02d.%02d.%d  %02d:%02d (%d)" : "%02d.%02d.%d  %02d:%02d", d, m, r, g / 100, g % 100, nr);
    return b;
  }

 private:
  struct Miejsce {
    uint32_t gdzie;
    int8_t naj;
  };
  static bool rozbierz_(char *b, Zapis &z) {  // od;ost;nazwa;BSSID;kanal;zabezpieczenia;najlepszy;ostatni;razy
    char *p[9];
    int n = 0;
    for (char *c = b; n < 9; c++) {
      p[n++] = c;
      if (!(c = strchr(c, ';'))) break;
      *c = 0;
    }
    if (n != 9 || !strchr(p[8], '\n')) return false;
    z.kanal = atoi(p[4]);
    if (!z.kanal) return false;
    z.od = p[0], z.ost = p[1], z.zabezp = p[5];
    z.nazwa = p[2][0] == '\'' && p[2][1] && strchr("=+-@", p[2][1]) ? p[2] + 1 : p[2];
    z.naj = atoi(p[6]);
    return true;
  }
  std::string sciezka_;
  std::vector<Miejsce> w_;
};

}  // namespace kolaj

#ifndef MONITOR_SAMA_LOGIKA
#include <atomic>
#include "esp_event.h"
#include "esp_wifi.h"
#include "esphome/components/logger/logger.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "dziennik.h"

namespace kolaj {

class MonitorSieci : public MonitorLogika {
 public:
  void (*po_przebiegu)() = nullptr;  // odświeżenie ekranu
  bool trwa() const { return s != nullptr; }
  int kanal() const { return kanal_; }
  // v0.63: po monitorowaniu ESPHome dostaje radio z powrotem po chwili, a gdy przez minutę się nie połączy - jeszcze raz
  bool wraca() const { return powrot_ != 0; }
  bool zajety() const { return trwa() || powrot_ == 1; }  // radio jeszcze niczyje

  static std::string katalog_sd() { return std::string(pogoda::SD_KATALOG) + "/monitor"; }

  bool start() {
    if (trwa()) return true;
    if (!(bufor_ = new (std::nothrow) MonOdczyt[BUFOR])) return false;
    if (!przygotuj((uint32_t) ::time(nullptr))) {
      delete[] bufor_;
      bufor_ = nullptr;
      return false;
    }
    koniec_powrotu_();
    katalog = katalog_sd();
    dopisz = [](const std::string &p, const std::string &t, const char *n) { return pogoda::sd.dopisz(p, t, n); };
    karta = [] { return pogoda::sd.zamontuj(); };
    kanal_ = 0;
    radio_ = false;
    od_ = esphome::millis();
    ost_t_ = ::time(nullptr);
    cisza_(true);
    esphome::wifi::global_wifi_component->disable();
    if (!zegar_) zegar_ = lv_timer_create([](lv_timer_t *t) { ((MonitorSieci *) lv_timer_get_user_data(t))->tik_(); }, 50, this);
    return true;
  }
  // koniec z zapisem; false = nie zapisało się i monitorowanie trwa dalej
  bool zakoncz(std::string &opis) {
    if (!trwa()) return true;
    const int n = razem;
    if (!zapisz((uint32_t) ::time(nullptr))) return false;
    opis = plik.empty() ? std::string(TL("Nie znaleziono zadnej sieci")) : esphome::str_sprintf(TL("Zapisano: %d"), n) + "\n" + plik.substr(4);
    przerwij();
    return true;
  }
  void przerwij() {
    if (!trwa()) return;
    if (zegar_) lv_timer_delete(zegar_);
    zegar_ = nullptr;
    if (radio_) {
      esp_wifi_scan_stop();
      esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, zdarzenie_);
      esp_wifi_stop();
    }
    delete[] bufor_;
    bufor_ = nullptr;
    zwolnij();
    cisza_(false);
    // w kolejce ESPHome czekają jeszcze zdarzenia ze skanowania; włączone od razu wzięłoby je za własne
    powrot_ = 1;
    drugi_raz_ = false;
    od_ = esphome::millis();
    zegar_ = lv_timer_create([](lv_timer_t *t) { ((MonitorSieci *) lv_timer_get_user_data(t))->powrot_tik_(); }, 200, this);
  }

 private:
  void koniec_powrotu_() {
    if (powrot_ && zegar_) lv_timer_delete(zegar_), zegar_ = nullptr;
    powrot_ = 0;
  }
  void powrot_tik_() {
    auto *w = esphome::wifi::global_wifi_component;
    const uint32_t ms = esphome::millis(), t = ms - od_;
    if (powrot_ == 1) {
      if (t < 1500) return;
      w->enable();
      powrot_ = 2;
      od_ = ms;
    } else if (w->is_connected() || w->is_disabled()) {  // wyłączone = radio wziął ktoś inny (WPS, pomiar poboru)
      koniec_powrotu_();
    } else if (t > 60000) {
      if (drugi_raz_) return koniec_powrotu_();
      ESP_LOGW("monitor", "Wi-Fi nie wrocilo, jeszcze raz");
      drugi_raz_ = true;
      w->disable();
      powrot_ = 1;
      od_ = ms;
    }
  }
  static const int BUFOR = 40, KANALY = 13;
  // ESPHome po każdym kanale ostrzega, że wyników już nie ma (zabrał je zdarzenie_) - w logu tylko śmieci
  static void cisza_(bool tak) {
#ifdef USE_LOGGER_RUNTIME_TAG_LEVELS
    esphome::logger::global_logger->set_log_level("wifi_esp32", tak ? ESPHOME_LOG_LEVEL_ERROR : ESPHOME_LOG_LEVEL_INFO);
#endif
  }
  // w zadaniu zdarzeń: wyniki trzeba zabrać, zanim zrobi to ESPHome (ono nie podaje rodzaju zabezpieczeń)
  static void zdarzenie_(void *x, esp_event_base_t, int32_t, void *) {
    auto *t = (MonitorSieci *) x;
    wifi_ap_record_t r;
    int n = 0;
    while (n < BUFOR && esp_wifi_scan_get_ap_record(&r) == ESP_OK) {
      MonOdczyt &o = t->bufor_[n++];
      memcpy(o.ssid, r.ssid, sizeof(o.ssid));
      o.ssid[32] = 0;
      memcpy(o.bssid, r.bssid, 6);
      o.rssi = r.rssi;
      o.kanal = r.primary;
      o.auth = r.authmode;
    }
    esp_wifi_clear_ap_list();
    t->jest_ = n;
    t->gotowe_ = true;
  }
  void tik_() {
    const uint32_t ms = esphome::millis(), t = (uint32_t) ::time(nullptr);
    if (!radio_) {
      if (ms - od_ < 1500) return;  // dopiero gdy ESPHome zatrzyma radio
      esp_err_t e = esp_wifi_set_mode(WIFI_MODE_STA);
      if (e == ESP_OK) e = esp_wifi_start();
      if (e == ESP_OK) e = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, zdarzenie_, this);
      if (e != ESP_OK) {
        ESP_LOGW("monitor", "Radio: %s", esp_err_to_name(e));
        od_ = ms;
        return;
      }
      radio_ = true;
      return skanuj_(ms);
    }
    if (ost_t_ < 1600000000 && t >= 1600000000) przesun(t - ost_t_);
    ost_t_ = t;
    if (!gotowe_ && ms - od_ < 2000) return;
    if (gotowe_)
      for (int i = 0; i < jest_; i++) widac(bufor_[i], t);
    else
      esp_wifi_scan_stop();
    if (kanal_ == KANALY) {
      if (pora_zapisu(t) && pogoda::sd.ok()) zapisz(t);
      if (po_przebiegu) po_przebiegu();
    }
    skanuj_(ms);
  }
  void skanuj_(uint32_t ms) {
    kanal_ = kanal_ % KANALY + 1;
    wifi_scan_config_t c = {};
    c.channel = kanal_;
    c.show_hidden = true;
    c.scan_time.active.min = 80;
    c.scan_time.active.max = 150;
    gotowe_ = false;
    od_ = ms;
    const esp_err_t e = esp_wifi_scan_start(&c, false);
    if (e != ESP_OK) ESP_LOGD("monitor", "Kanal %d: %s", kanal_, esp_err_to_name(e));  // następna próba po 2 s
  }
  MonOdczyt *bufor_ = nullptr;
  std::atomic<bool> gotowe_{false};
  std::atomic<int> jest_{0};
  int kanal_ = 0;
  bool radio_ = false, drugi_raz_ = false;
  uint8_t powrot_ = 0;  // 1 = czeka na włączenie Wi-Fi, 2 = czeka na połączenie
  uint32_t od_ = 0, ost_t_ = 0;
  lv_timer_t *zegar_ = nullptr;
};
inline MonitorSieci monitor;

}  // namespace kolaj
#endif
