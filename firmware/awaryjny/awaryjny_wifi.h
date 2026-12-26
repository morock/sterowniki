// Łączenie z Wi-Fi w programie awaryjnym (v1.3): lista sieci, hasło z ekranu, WPS i strona we własnej sieci modułu.
//
// Bez połączenia ESPHome ciągle sam szuka i łączy, więc radio bywa zajęte. Na czas szukania jego obsługa Wi-Fi jest
// wyłączona (tak jak w moduly/monitor_sieci.h), a wraca po wyjściu z listy. Nowa sieć trafia do listy programu
// głównego (NVS "kolaj_wifi") i moduł uruchamia się ponownie.
#pragma once
#include <atomic>
#include <mutex>
#include "esp_event.h"
#include "esp_wifi.h"
#include "nvs.h"
#include "wps.h"
#include "awaryjny_system.h"

namespace kolaj {

// ESPHome nie włącza własnej sieci modułu, gdy nie zna żadnej innej, a jego funkcje od tego są chronione.
// Jawna konkretyzacja szablonu może wskazać chronioną metodę (jedyna droga: klasa jest "final").
template<typename Z, typename Z::Typ M> struct AwOtworz {
  friend typename Z::Typ aw_metoda(Z) { return M; }
};
struct AwWlaczAp {
  using Typ = void (esphome::wifi::WiFiComponent::*)();
  friend Typ aw_metoda(AwWlaczAp);
};
struct AwZapomnijAp {
  using Typ = void (esphome::wifi::WiFiComponent::*)();
  friend Typ aw_metoda(AwZapomnijAp);
};
struct AwTrybWifi {
  using Typ = bool (esphome::wifi::WiFiComponent::*)(esphome::optional<bool>, esphome::optional<bool>);
  friend Typ aw_metoda(AwTrybWifi);
};
template struct AwOtworz<AwWlaczAp, &esphome::wifi::WiFiComponent::setup_ap_config_>;
template struct AwOtworz<AwZapomnijAp, &esphome::wifi::WiFiComponent::forget_ap_>;
template struct AwOtworz<AwTrybWifi, &esphome::wifi::WiFiComponent::wifi_mode_>;

// układ jak SiecWifi w moduly/uklad.h
inline bool aw_zapisz_siec(const std::string &ssid, const std::string &haslo) {
  static constexpr int ILE = 3;
  struct Siec { char ssid[33], haslo[65]; } s[ILE] = {}, n[ILE] = {};
  if (ssid.empty() || ssid.size() > 32 || haslo.size() > 64) return false;
  nvs_handle_t h;
  if (nvs_open("kolaj_wifi", NVS_READWRITE, &h) != ESP_OK) return false;
  size_t r = sizeof(s);
  if (nvs_get_blob(h, "sieci", s, &r) != ESP_OK || r != sizeof(s)) memset(s, 0, sizeof(s));
  memcpy(n[0].ssid, ssid.data(), ssid.size());
  memcpy(n[0].haslo, haslo.data(), haslo.size());
  int k = 1;
  for (auto &x : s) {
    x.ssid[32] = x.haslo[64] = 0;
    if (x.ssid[0] && ssid != x.ssid && k < ILE) n[k++] = x;
  }
  const bool ok = nvs_set_blob(h, "sieci", n, sizeof(n)) == ESP_OK && nvs_commit(h) == ESP_OK;
  nvs_close(h);
  return ok;
}

class AwWifi {
 public:
  const char *haslo_ap = "";

  // formularz na stronie: działa w zadaniu serwera, zapisuje pętla programu
  void ze_strony(const std::string &ssid, const std::string &haslo) {
    std::lock_guard<std::mutex> b(m_);
    www_ssid_ = ssid, www_haslo_ = haslo, www_ = true;
  }
  // true = to była akcja Wi-Fi
  bool akcja(AwAkcja a) {
    auto *w = esphome::wifi::global_wifi_component;
    od_ruchu_ = esphome::millis();
    switch (a) {
      case AA_SKANUJ:
        if (stan_ == ODDAJE) stan_ = GASI, od_ = esphome::millis();
        if (stan_ == WLASNA) {
          awaryjny.szukam_sieci();
          w->disable();
          (w->*aw_metoda(AwZapomnijAp{}))();
          (w->*aw_metoda(AwTrybWifi{}))(false, false);
          stan_ = GASI, od_ = esphome::millis();
          return true;
        }
        if (stan_ != NIC && stan_ != MAM) return true;
        awaryjny.szukam_sieci();
        if (stan_ == MAM) return skanuj_(), true;
        if (w->is_connected()) return skanuj_(), true;
        w->disable();
        stan_ = GASI, od_ = esphome::millis();
        return true;
      case AA_POLACZ: polacz_(awaryjny.wybrana, awaryjny.wpis); return true;
      case AA_WPS:
        if (stan_ == SZUKA) koniec_skanu_();
        wylacz_radio_();
        wps.start();
        stan_ = WPS_TRWA;
        pokaz_("Łączenie przez WPS", "Naciśnij przycisk WPS w routerze.\nCzekam 2 minuty...");
        return true;
      case AA_WLASNA:
        if (stan_ == SZUKA) koniec_skanu_();
        wylacz_radio_();
        w->disable();
        stan_ = WLASNA_CZEKA, od_ = esphome::millis();
        pokaz_("Własna sieć modułu", "Włączam...");
        return true;
      default: return false;
    }
  }
  // co 40 ms
  void tick() {
    const uint32_t ms = esphome::millis();
    auto *w = esphome::wifi::global_wifi_component;
    if (!sluchacz_) sluchacz_ = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, rozlaczenie_, this) == ESP_OK;
    if (www_) {
      std::string s, h;
      {
        std::lock_guard<std::mutex> b(m_);
        s = www_ssid_, h = www_haslo_, www_ = false;
      }
      polacz_(s, h);
    }
    if (restart_ && ms - restart_ > 2500) {
      restart_ = 0;
      esphome::App.safe_reboot();
    }
    switch (stan_) {
      case NIC:
        // moduł nie zna żadnej sieci: bez tego nie byłoby widać nawet jego własnej
        if (!restart_ && ms > 8000 && !w->has_sta()) wlasna_();
        break;
      case GASI:
        if (ms - od_ < 1500) break;  // dopiero gdy ESPHome zatrzyma radio
        if (esp_wifi_set_mode(WIFI_MODE_STA) == ESP_OK && esp_wifi_start() == ESP_OK) przejete_ = true, skanuj_();
        else od_ = ms;
        break;
      case SZUKA:
        if (gotowe_) {
          std::vector<AwFala> s;
          {
            std::lock_guard<std::mutex> b(m_);
            s.swap(wynik_);
          }
          koniec_skanu_();
          awaryjny.sa_sieci(std::move(s));
        } else if (ms - od_ > 12000) {
          koniec_skanu_();
          awaryjny.sa_sieci({});
        }
        break;
      case WPS_TRWA:
        if (ms - od_ < 1000) break;
        od_ = ms;
        if (!wps.tick()) {
          if (wps.trwa() && wps.zostalo() % 10 == 0) pokaz_("Łączenie przez WPS", "Naciśnij przycisk WPS w routerze.\nZostało " + std::to_string(wps.zostalo()) + " s.");
          break;
        }
        if (wps.stan() == Wps::UDANE) stan_ = MAM, polacz_(wps.ssid, wps.haslo);
        else if (wps.stan() == Wps::NIEUDANE) stan_ = NIC, pokaz_("Łączenie przez WPS", "Nie udało się. Naciśnij najpierw przycisk\nw routerze, potem WPS na ekranie, albo\nwybierz sieć z listy i wpisz hasło.");
        break;
      case WLASNA_CZEKA:
        if (ms - od_ > 1500) wlasna_();
        break;
      case ODDAJE:
        if (ms - od_ > 1500) stan_ = NIC, w->enable();  // w kolejce ESPHome były jeszcze zdarzenia z naszego szukania
        break;
      default: break;
    }
    const bool lista = awaryjny.strona == AS_SIECI || awaryjny.strona == AS_HASLO;
    if (lista && ms - od_ruchu_ > 180000) awaryjny.strona = AS_POWOD, awaryjny.brudny = true;  // nikogo nie ma: wracamy do pobierania
    if (stan_ == WPS_TRWA && awaryjny.strona != AS_LISTA) wps.przerwij(), stan_ = NIC;
    if (!lista && przejete_ && stan_ == MAM && !restart_) wylacz_radio_(), stan_ = ODDAJE, od_ = ms;
  }

 private:
  enum Stan : uint8_t { NIC, GASI, SZUKA, MAM, ODDAJE, WPS_TRWA, WLASNA_CZEKA, WLASNA };
  static void pokaz_(const char *tytul, const std::string &t) {
    awaryjny.strona = AS_LISTA, awaryjny.lista_tytul = tytul, awaryjny.lista = t, awaryjny.brudny = true;
  }
  void polacz_(const std::string &ssid, const std::string &haslo) {
    if (restart_) return;
    if (!aw_haslo_dobre(haslo)) return pokaz_("Wi-Fi", "Hasło ma od 8 do 63 znaków, a przy sieci\nbez hasła zostaje puste.");
    if (!aw_zapisz_siec(ssid, haslo)) return pokaz_("Wi-Fi", "Nie udało się zapisać sieci.");
    restart_ = esphome::millis() | 1;
    pokaz_("Wi-Fi", "Zapisane: " + ssid.substr(0, 24) + "\nUruchamiam się ponownie i łączę.\nTo potrwa kilkanaście sekund.");
  }
  void wlasna_() {
    auto *w = esphome::wifi::global_wifi_component;
    w->clear_sta();
    (w->*aw_metoda(AwWlaczAp{}))();
    const bool sam = stan_ == NIC;
    stan_ = WLASNA;
    if (sam) return;
    pokaz_("Własna sieć modułu", "1. W telefonie wybierz sieć " + awaryjny.siec_awaryjna + (haslo_ap[0] ? std::string(",\n    hasło ") + haslo_ap : "") + "\n2. Otwórz http://192.168.4.1\n    login admin, hasło " +
                                     (awaryjny.haslo.empty() ? "strony modułu" : awaryjny.haslo) + "\n3. Wpisz sieć Wi-Fi i jej hasło\n    albo wyślij plik z programem.");
  }
  void wylacz_radio_() {
    if (!przejete_) return;
    esp_wifi_scan_stop();
    esp_wifi_stop();
    przejete_ = false;
  }
  void skanuj_() {
    wifi_scan_config_t c = {};
    c.scan_time.active.min = 100;
    c.scan_time.active.max = 200;
    gotowe_ = false;
    stan_ = SZUKA, od_ = esphome::millis();
    esp_err_t e = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, wyniki_, this);
    if (e == ESP_OK) e = esp_wifi_scan_start(&c, false);
    if (e != ESP_OK) {
      ESP_LOGW("awaryjny", "Szukanie sieci: %s", esp_err_to_name(e));
      koniec_skanu_();
      awaryjny.sa_sieci({});
    }
  }
  void koniec_skanu_() {
    esp_event_handler_unregister(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, wyniki_);
    stan_ = przejete_ ? MAM : NIC;
  }
  // w zadaniu zdarzeń: przed ESPHome, które wyniki by skasowało
  static void wyniki_(void *x, esp_event_base_t, int32_t, void *) {
    auto *t = (AwWifi *) x;
    std::lock_guard<std::mutex> b(t->m_);
    t->wynik_.clear();
    wifi_ap_record_t r;
    while (t->wynik_.size() < 40 && esp_wifi_scan_get_ap_record(&r) == ESP_OK)
      t->wynik_.push_back({(const char *) r.ssid, r.primary, r.rssi, r.authmode != WIFI_AUTH_OPEN && r.authmode != WIFI_AUTH_OWE});
    esp_wifi_clear_ap_list();
    t->gotowe_ = true;
  }
  static void rozlaczenie_(void *, esp_event_base_t, int32_t, void *d) {
    const auto *r = (const wifi_event_sta_disconnected_t *) d;
    if (!r) return;
    const int p = r->reason;
    if (p == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || p == WIFI_REASON_AUTH_FAIL || p == WIFI_REASON_HANDSHAKE_TIMEOUT || p == WIFI_REASON_MIC_FAILURE) awaryjny.zle_haslo = true;
  }
  std::mutex m_;
  std::vector<AwFala> wynik_;
  std::string www_ssid_, www_haslo_;
  std::atomic<bool> gotowe_{false}, www_{false};
  Stan stan_ = NIC;
  bool przejete_ = false, sluchacz_ = false;
  uint32_t od_ = 0, od_ruchu_ = 0, restart_ = 0;
};
inline AwWifi aw_wifi;

}  // namespace kolaj
