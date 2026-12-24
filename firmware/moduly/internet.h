// =====================================================================
//  EspTool 2,8" - pogoda z internetu i wyszukiwarka miast (Open-Meteo.com, bez konta)
//
//  Zwykłe HTTP bez szyfrowania: odpowiedź ma poniżej 1 kB, a TLS zająłby ok. 40 kB RAM,
//  których moduł pieca nie ma. Do serwisu trafiają tylko współrzędne wybranego miasta
//  i tekst wpisany w wyszukiwarce.
//  Połączenie działa w osobnym, krótkim zadaniu, więc ekran i podajnik nie czekają.
// =====================================================================
#pragma once
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include "jezyk.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/netdb.h"
#include "lwip/sockets.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "pogoda.h"

namespace kolaj {

struct PogodaNet {
  float teraz, wiatr;
  int kod;
  float min[3], max[3];
  int kod_dnia[3], opad[3];  // opad: szansa w %
};
struct Miasto {
  char nazwa[24], region[32];
  float lat, lon;
};

inline const char *pogoda_opis(int k) {  // kody WMO
  return k < 0 ? "" : k == 0 ? TL("bezchmurnie") : k <= 2 ? TL("czesc. chmury") : k == 3 ? TL("pochmurno") : k <= 48 ? TL("mgla") : k <= 57 ? TL("mzawka") : k <= 67 ? TL("deszcz")
         : k <= 77 ? TL("snieg") : k <= 82 ? TL("deszcz") : k <= 86 ? TL("snieg") : TL("burza");
}

class Internet {
 public:
  PogodaNet p{};
  Miasto wyniki[5] = {};
  int ile = 0;
  bool szuka = false, blad = false;  // wyszukiwarka
  uint32_t kiedy = 0;                // ostatnia dobra pogoda (millis), 0 = jeszcze nie było

  bool jest() const { return kiedy && esphome::millis() - kiedy < 3 * 3600000u; }
  void pobierz(float lat, float lon) {
    proba_ = esphome::millis() | 1;
    start_(false, esphome::str_sprintf("GET /v1/forecast?latitude=%.2f&longitude=%.2f&current=temperature_2m,weather_code,wind_speed_10m&daily=weather_code,"
                                       "temperature_2m_max,temperature_2m_min,precipitation_probability_max&forecast_days=3&timezone=auto", lat, lon));
  }
  void szukaj(const std::string &nazwa) {
    std::string n;
    for (uint8_t c : nazwa) n += isalnum(c) ? std::string(1, (char) c) : esphome::str_sprintf("%%%02X", c);
    ile = 0;
    blad = false;
    szuka = start_(true, "GET /v1/search?name=" + n + "&count=5&language=pl&format=json");
    blad = !szuka;
  }
  // co sekundę; potrzebna = ktoś patrzy na pogodę. true = są nowe dane
  bool tick(bool potrzebna, bool siec, float lat, float lon) {
    if (stan_ == GOTOWE) {
      const bool dobrze = miasto_ ? czytaj_miasta_() : czytaj_pogode_();
      ESP_LOGI("internet", "%s: %s", miasto_ ? "Miasta" : "Pogoda", dobrze ? "ok" : "brak odpowiedzi");
      free(buf_);
      buf_ = nullptr;
      if (miasto_) szuka = false, blad = !dobrze;
      stan_ = WOLNE;
      return true;
    }
    // co 30 minut, po nieudanej próbie co 2 minuty
    if (potrzebna && siec && stan_ == WOLNE && esphome::millis() > 45000 &&  // zaraz po starcie RAM zabiera łączenie z siecią i HA (v0.41)
       
        (!proba_ || esphome::millis() - proba_ > (kiedy && proba_ && kiedy - proba_ < 60000u ? 1800000u : 120000u)))
      pobierz(lat, lon);
    return false;
  }
  bool zajety() const { return stan_ != WOLNE; }
  void od_nowa() { kiedy = proba_ = 0; }

 private:
  enum Stan : uint8_t { WOLNE, PRACUJE, GOTOWE };
  static const int BUF = 4096;

  bool start_(bool miasto, const std::string &zapytanie) {
    if (stan_ != WOLNE) return false;
    buf_ = (char *) malloc(BUF);
    if (!buf_) return false;
    miasto_ = miasto;
    buf_[0] = 0;
    strncpy(zap_, zapytanie.c_str(), sizeof(zap_) - 1);
    stan_ = PRACUJE;
    if (xTaskCreate(zadanie_, "internet", 4096, this, 1, nullptr) == pdPASS) return true;
    free(buf_);
    buf_ = nullptr;
    stan_ = WOLNE;
    return false;
  }
  static void zadanie_(void *x) {
    auto *t = static_cast<Internet *>(x);
    t->polacz_();
    t->stan_ = GOTOWE;
    vTaskDelete(nullptr);
  }
  void polacz_() {
    const char *host = miasto_ ? "geocoding-api.open-meteo.com" : "api.open-meteo.com";
    addrinfo h = {}, *a = nullptr;
    h.ai_family = AF_INET;
    h.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, "80", &h, &a) != 0 || !a) return;
    int s = ::socket(a->ai_family, a->ai_socktype, 0);
    if (s >= 0) {
      timeval tv = {8, 0};
      ::setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
      ::setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
      if (::connect(s, a->ai_addr, a->ai_addrlen) == 0) {
        // HTTP/1.0: cała odpowiedź w jednym kawałku, serwer sam zamyka połączenie
        auto wyslij = [s](const char *x) { return ::send(s, x, strlen(x), 0) == (int) strlen(x); };
        if (wyslij(zap_) && wyslij(" HTTP/1.0\r\nHost: ") && wyslij(host) && wyslij("\r\nConnection: close\r\n\r\n")) {
          int n = 0, r;
          while (n < BUF - 1 && (r = ::recv(s, buf_ + n, BUF - 1 - n, 0)) > 0) n += r;
          buf_[n] = 0;
        }
      }
      ::close(s);
    }
    freeaddrinfo(a);
  }
  // treść odpowiedzi albo nullptr
  const char *tresc_() const {
    if (strncmp(buf_, "HTTP/1.", 7) != 0 || strncmp(buf_ + 8, " 200", 4) != 0) return nullptr;
    const char *t = strstr(buf_, "\r\n\r\n");
    return t ? t + 4 : nullptr;
  }
  static float liczba_(const char *t, const char *pole, float brak = NAN) {
    std::string k = std::string("\"") + pole + "\":";
    const char *x = t ? strstr(t, k.c_str()) : nullptr;
    if (!x) return brak;
    x += k.size();
    return *x == '-' || isdigit((uint8_t) *x) ? strtof(x, nullptr) : brak;
  }
  static void tablica_(const char *t, const char *pole, float *w, int ile) {
    std::string k = std::string("\"") + pole + "\":[";
    const char *x = strstr(t, k.c_str());
    for (int i = 0; i < ile; i++) w[i] = NAN;
    if (!x) return;
    x += k.size();
    for (int i = 0; i < ile && *x && *x != ']'; i++) {
      if (*x == '-' || isdigit((uint8_t) *x)) w[i] = strtof(x, nullptr);
      while (*x && *x != ',' && *x != ']') x++;
      if (*x == ',') x++;
    }
  }
  bool czytaj_pogode_() {
    const char *t = tresc_();
    const char *c = t ? strstr(t, "\"current\":{") : nullptr, *d = t ? strstr(t, "\"daily\":{") : nullptr;
    if (!c || !d) return false;
    PogodaNet n;
    n.teraz = liczba_(c, "temperature_2m");
    n.wiatr = liczba_(c, "wind_speed_10m");
    n.kod = (int) liczba_(c, "weather_code", -1);
    float k[3], o[3];
    tablica_(d, "weather_code", k, 3);
    tablica_(d, "temperature_2m_max", n.max, 3);
    tablica_(d, "temperature_2m_min", n.min, 3);
    tablica_(d, "precipitation_probability_max", o, 3);
    for (int i = 0; i < 3; i++) {
      n.kod_dnia[i] = std::isnan(k[i]) ? -1 : (int) k[i];
      n.opad[i] = std::isnan(o[i]) ? -1 : (int) o[i];
    }
    if (std::isnan(n.teraz)) return false;
    p = n;
    kiedy = esphome::millis() | 1;
    return true;
  }
  static void napis_(const char *t, const char *koniec, const char *pole, char *cel, size_t ile_zn) {
    cel[0] = 0;
    std::string k = std::string("\"") + pole + "\":\"";
    const char *x = strstr(t, k.c_str());
    if (!x || x >= koniec) return;
    x += k.size();
    const char *e = strchr(x, '"');
    if (!e) return;
    std::string w = pogoda::bez_ogonkow(std::string(x, e - x));
    if (w.rfind("Wojewodztwo ", 0) == 0) w = "woj. " + w.substr(12);
    strncpy(cel, w.c_str(), ile_zn - 1);
    cel[ile_zn - 1] = 0;
  }
  bool czytaj_miasta_() {
    const char *t = tresc_();
    ile = 0;
    if (!t) return false;
    while (ile < 5 && (t = strstr(t, "{\"id\":")) != nullptr) {
      const char *e = strstr(t + 5, "{\"id\":");
      if (!e) e = t + strlen(t);
      Miasto &m = wyniki[ile];
      napis_(t, e, "name", m.nazwa, sizeof(m.nazwa));
      napis_(t, e, "admin1", m.region, sizeof(m.region));
      if (!m.region[0]) napis_(t, e, "country", m.region, sizeof(m.region));
      m.lat = liczba_(t, "latitude");
      m.lon = liczba_(t, "longitude");
      if (m.nazwa[0] && !std::isnan(m.lat) && !std::isnan(m.lon)) ile++;
      t = e;
    }
    return true;
  }

  std::atomic<uint8_t> stan_{WOLNE};
  bool miasto_ = false;
  char *buf_ = nullptr;
  char zap_[260] = "";
  uint32_t proba_ = 0;
};
inline Internet internet;

}  // namespace kolaj
