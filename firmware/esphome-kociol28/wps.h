// =====================================================================
//  EspTool 2,8" - łączenie z siecią przyciskiem WPS w routerze
//
//  ESPHome nie zna WPS, dlatego na czas parowania (do 2 minut) jego obsługa Wi-Fi jest
//  wyłączona, a radio prowadzi ta klasa. Po udanym parowaniu nazwa i hasło trafiają do
//  listy sieci (uklad.h) i moduł uruchamia się ponownie; inaczej wraca do dawnej sieci.
//  Hasło nie jest nigdzie wypisywane.
// =====================================================================
#pragma once
#include <atomic>
#include <cstring>
#include <string>
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_wps.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace kolaj {

class Wps {
 public:
  enum Stan : uint8_t { NIC, START, CZEKA, UDANE, NIEUDANE };
  std::string ssid, haslo;  // po udanym parowaniu

  Stan stan() const { return (Stan) stan_.load(); }
  bool trwa() const { return stan_ == START || stan_ == CZEKA; }
  int zostalo() const {
    const uint32_t s = (esphome::millis() - od_) / 1000;
    return s < 120 ? 120 - s : 0;
  }
  void start() {
    if (trwa()) return;
    stan_ = START;
    od_ = esphome::millis();
    esphome::wifi::global_wifi_component->disable();
  }
  void przerwij() {
    if (trwa()) koniec_(NIEUDANE);
  }
  // co sekundę w pętli głównej; true = stan się zmienił
  bool tick() {
    if (stan_ == START && esphome::millis() - od_ > 1500) {  // dopiero gdy ESPHome zatrzymał radio
      esp_err_t e = esp_wifi_set_mode(WIFI_MODE_STA);
      if (e == ESP_OK) e = esp_wifi_start();
      if (e == ESP_OK) e = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, zdarzenie_, this);
      esp_wps_config_t c = WPS_CONFIG_INIT_DEFAULT(WPS_TYPE_PBC);
      if (e == ESP_OK) e = esp_wifi_wps_enable(&c);
      if (e == ESP_OK) e = esp_wifi_wps_start(0);
      ESP_LOGI("wps", "Parowanie: %s", esp_err_to_name(e));
      stan_ = CZEKA;
      if (e != ESP_OK) koniec_(NIEUDANE);
      return true;
    }
    if (stan_ != CZEKA) return false;
    const uint8_t w = wynik_.exchange(0);
    if (w == 1) {
      wifi_config_t k = {};
      if (dane_.ap_cred_cnt > 0) {
        ssid.assign((const char *) dane_.ap_cred[0].ssid, strnlen((const char *) dane_.ap_cred[0].ssid, 32));
        haslo.assign((const char *) dane_.ap_cred[0].passphrase, strnlen((const char *) dane_.ap_cred[0].passphrase, 64));
      } else if (esp_wifi_get_config(WIFI_IF_STA, &k) == ESP_OK) {
        ssid.assign((const char *) k.sta.ssid, strnlen((const char *) k.sta.ssid, 32));
        haslo.assign((const char *) k.sta.password, strnlen((const char *) k.sta.password, 64));
      }
      memset(&dane_, 0, sizeof(dane_));
      koniec_(ssid.empty() ? NIEUDANE : UDANE);
      return true;
    }
    if (w == 2 || zostalo() == 0) {
      koniec_(NIEUDANE);
      return true;
    }
    return false;
  }

 private:
  static void zdarzenie_(void *x, esp_event_base_t, int32_t id, void *d) {
    auto *t = static_cast<Wps *>(x);
    if (id == WIFI_EVENT_STA_WPS_ER_SUCCESS) {
      memset(&t->dane_, 0, sizeof(t->dane_));
      if (d) t->dane_ = *static_cast<wifi_event_sta_wps_er_success_t *>(d);
      t->wynik_ = 1;
    } else if (id == WIFI_EVENT_STA_WPS_ER_FAILED || id == WIFI_EVENT_STA_WPS_ER_TIMEOUT || id == WIFI_EVENT_STA_WPS_ER_PBC_OVERLAP) {
      t->wynik_ = 2;
    }
  }
  void koniec_(Stan s) {
    esp_event_handler_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, zdarzenie_);
    esp_wifi_wps_disable();
    esp_wifi_disconnect();
    esp_wifi_stop();
    stan_ = s;
    ESP_LOGI("wps", "Koniec: %s", s == UDANE ? "udane" : "nieudane");
    if (s != UDANE) esphome::wifi::global_wifi_component->enable();  // udane kończy się restartem
  }
  std::atomic<uint8_t> stan_{NIC}, wynik_{0};
  uint32_t od_ = 0;
  wifi_event_sta_wps_er_success_t dane_{};
};
inline Wps wps;

}  // namespace kolaj
