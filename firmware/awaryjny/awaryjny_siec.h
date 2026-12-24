// Diagnostyka sieci w programie awaryjnym: sieci w okolicy, odpowiedzi routera i internetu, wykresy zapisane przez program główny.
#pragma once
#include <atomic>
#include <ctime>
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "lwip/netdb.h"
#include "ping/ping_sock.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "trwaly.h"
#include "awaryjny.h"

namespace kolaj {

// ok. 2 s; pętla programu w tym czasie stoi
inline std::string aw_skanuj() {
  wifi_scan_config_t c = {};
  c.show_hidden = true;
  if (esp_wifi_scan_start(&c, true) != ESP_OK) return "Radio jest teraz zajęte łączeniem.\nSpróbuj jeszcze raz za kilka sekund.";
  uint16_t ile = 0;
  esp_wifi_scan_get_ap_num(&ile);
  std::vector<AwFala> s;
  wifi_ap_record_t r;
  for (int i = 0; i < ile && i < 40 && esp_wifi_scan_get_ap_record(&r) == ESP_OK; i++) s.push_back({(const char *) r.ssid, r.primary, r.rssi});
  esp_wifi_clear_ap_list();
  return aw_opis_sieci(std::move(s), awaryjny.siec);
}

struct AwPing {
  SemaphoreHandle_t koniec;
  AwLacze l;
};
inline AwLacze aw_ping(const ip_addr_t &adres, int ile) {
  AwPing p = {xSemaphoreCreateBinary(), {}};
  if (!p.koniec) return p.l;
  esp_ping_config_t c = ESP_PING_DEFAULT_CONFIG();
  c.target_addr = adres;
  c.count = ile;
  c.interval_ms = 200;
  c.timeout_ms = 1000;
  esp_ping_callbacks_t f = {};
  f.cb_args = &p;
  f.on_ping_end = [](esp_ping_handle_t h, void *a) {
    auto *p = (AwPing *) a;
    uint32_t w = 0, o = 0, ms = 0;
    esp_ping_get_profile(h, ESP_PING_PROF_REQUEST, &w, sizeof(w));
    esp_ping_get_profile(h, ESP_PING_PROF_REPLY, &o, sizeof(o));
    esp_ping_get_profile(h, ESP_PING_PROF_DURATION, &ms, sizeof(ms));
    p->l = {(int) w, (int) o, (int) (o ? ms / o : 0)};
    xSemaphoreGive(p->koniec);
  };
  esp_ping_handle_t h;
  if (esp_ping_new_session(&c, &f, &h) == ESP_OK) {
    if (esp_ping_start(h) == ESP_OK) xSemaphoreTake(p.koniec, portMAX_DELAY);  // kończy się sam: ile * (1 s + 0,2 s)
    esp_ping_delete_session(h);
    vTaskDelay(pdMS_TO_TICKS(50));
  }
  vSemaphoreDelete(p.koniec);
  return p.l;
}
// test idzie we własnym zadaniu, wynik odbiera pętla programu
struct AwTestLacza {
  std::atomic<int> stan{0};  // 1 = trwa, 2 = gotowy
  char router[20] = "?";
  AwLacze r, i;
  int dns = -1;
};
inline AwTestLacza aw_test_lacza;
inline void aw_test_lacza_start() {
  if (aw_test_lacza.stan == 1) return;
  aw_test_lacza.stan = 1;
  const bool ok = xTaskCreate([](void *) {
    auto &t = aw_test_lacza;
    esp_netif_ip_info_t n = {};
    esp_netif_t *s = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (!s) s = esp_netif_get_default_netif();
    if (s) esp_netif_get_ip_info(s, &n);
    snprintf(t.router, sizeof(t.router), IPSTR, IP2STR(&n.gw));
    ip_addr_t a = {};
    ip_addr_set_ip4_u32(&a, n.gw.addr);
    t.r = n.gw.addr ? aw_ping(a, 10) : AwLacze{};
    ipaddr_aton("1.1.1.1", &a);
    t.i = aw_ping(a, 5);
    const int64_t t0 = esp_timer_get_time();
    addrinfo h = {}, *w = nullptr;
    h.ai_family = AF_INET;
    t.dns = getaddrinfo("example.com", "80", &h, &w) == 0 ? (int) ((esp_timer_get_time() - t0) / 1000) : -1;
    if (w) freeaddrinfo(w);
    t.stan = 2;
    vTaskDelete(nullptr);
  }, "lacze", 4096, nullptr, 2, nullptr) == pdPASS;
  if (!ok) aw_test_lacza.stan = 0;
}
// co sekundę
inline void aw_test_lacza_odbierz() {
  if (aw_test_lacza.stan != 2) return;
  aw_test_lacza.stan = 0;
  if (awaryjny.lista_tytul != "Test połączenia") return;  // w międzyczasie wybrano coś innego
  awaryjny.lista = aw_opis_lacza(aw_test_lacza.router, aw_test_lacza.r, aw_test_lacza.i, aw_test_lacza.dns, awaryjny.rssi);
  awaryjny.brudny = true;
}

// wykres zapisany przez program główny (trwaly.h, od wersji 0.52)
inline void aw_stary_wykres(bool bateria) {
  static const int KROK[4] = {1, 1, 4, 15};
  AwWykres &w = awaryjny.w_stary;
  w.czysc();
  awaryjny.stary_do.clear();
  if (!awaryjny.okres) return;
  WykDni z(bateria ? "bateria" : "wifi", bateria);
  if (!z.ostatni_zapis()) return;
  const int krok = KROK[awaryjny.okres], razy = awaryjny.okres == 1 ? 2 : 1, ile = AwWykres::ILE / razy;  // 24 h: punkt ma dwie kolumny
  auto *a = (int16_t *) malloc(ile * 3);
  if (!a) return;
  auto *b = (uint8_t *) (a + ile);
  z.widok(ile, krok, a, b, bateria ? 0 : ZAS_ROZL);
  for (int i = 0; i < AwWykres::ILE; i++) {
    const int k = i / razy;
    if (bateria) w.w[i] = a[k] ? a[k] : AwWykres::BRAK;
    else if (b[k] && (b[k] & 127) != ZAS_BRAK) w.w[i] = -(b[k] & 127);
    w.zanik[i] = !bateria && b[k] >> 7;
  }
  free(a);
  setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
  tzset();
  const time_t c = z.czas();
  struct tm t;
  localtime_r(&c, &t);
  char s[20];
  strftime(s, sizeof(s), "%d.%m, %H:%M", &t);
  awaryjny.stary_do = s;
}

}  // namespace kolaj
