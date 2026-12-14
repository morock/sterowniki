// EspTool - Pogodynka 7" (ESP32-8048S070C, 800x480)
//
// Pogoda z internetu (open-meteo.com, bez klucza i bez rejestracji):
//  - teraz: temperatura, odczuwalna, wilgotność, ciśnienie, wiatr, porywy,
//    zachmurzenie, opad,
//  - co godzinę na 7 dni (na ekranie co 3 godziny),
//  - 7 dni: max/min, opad, szansa opadu, wschód/zachód słońca, UV,
//  - jakość powietrza (PM2.5, PM10, europejski indeks AQI).
// Miejsce: wpisz nazwę miejscowości w panelu WWW - współrzędne znajdą się same
// (geokodowanie open-meteo), albo podaj szerokość/długość ręcznie.
//
// Pobieranie działa w osobnym zadaniu w tle; ekran jest odświeżany w głównej
// pętli ESPHome (LVGL nie jest wielowątkowy).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include <ctime>
#include <mutex>
#include <string>
#include "lvgl.h"
#include "esp_http_client.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_heap_caps.h"
#include <new>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace pog7 {

static const char *const TAG = "pogoda";

inline uint32_t teraz_ms() { return (uint32_t) (esp_timer_get_time() / 1000); }

// =====================================================================
// Dane
// =====================================================================
constexpr int MAX_H = 7 * 24;
constexpr int MAX_D = 7;

struct Dane {
  bool ok = false;
  time_t pobrano = 0;  // czas pobrania (unix)
  // teraz
  float temp = NAN, odcz = NAN, wilg = NAN, cisn = NAN, wiatr = NAN, porywy = NAN, opad = NAN;
  int kier = -1, chmury = -1, kod = -1, dzien = 1;
  // co godzinę
  int nh = 0;
  time_t ht[MAX_H];
  float htemp[MAX_H];
  float hopad[MAX_H];
  int8_t hszansa[MAX_H];
  int16_t hkod[MAX_H];
  uint8_t hdzien[MAX_H];
  // dni
  int nd = 0;
  time_t dt[MAX_D], wschod[MAX_D], zachod[MAX_D];
  float dmax[MAX_D], dmin[MAX_D], dopad[MAX_D], duv[MAX_D], dwiatr[MAX_D];
  int dszansa[MAX_D], dkod[MAX_D];
};

struct Powietrze {
  bool ok = false;
  float pm25 = NAN, pm10 = NAN, aqi = NAN;
};

inline std::mutex mx;
// duże struktury w PSRAM - wewnętrzny RAM zostaje dla Wi-Fi
inline Dane *nowe_dane() {
  void *p = heap_caps_calloc(1, sizeof(Dane), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = calloc(1, sizeof(Dane));
  return new (p) Dane();
}
inline Dane &dane = *nowe_dane();  // chronione mx
inline Powietrze powietrze;  // chronione mx
inline std::string blad;     // chronione mx
inline volatile uint32_t wersja = 0;  // rośnie po każdym nowym pobraniu

// ustawienia (z głównej pętli)
inline volatile float szer = 52.23f, dlug = 21.01f;
inline volatile bool odswiez_teraz = false;
inline volatile uint32_t co_ile_min = 10;
inline volatile bool wifi_ok = false;

// geokodowanie: główna pętla wpisuje nazwę, zadanie zwraca wynik
inline std::string geo_nazwa;     // chronione mx
inline volatile bool geo_szukaj = false;
inline volatile bool geo_gotowe = false;
inline float geo_szer = NAN, geo_dlug = NAN;
inline std::string geo_wynik;     // chronione mx (opis znalezionego miejsca albo błąd)

// =====================================================================
// HTTP i prosty odczyt JSON (odpowiedzi open-meteo są zwarte, bez spacji)
// =====================================================================
inline esp_err_t pobierz(const char *url, std::string &out, size_t max_bajtow) {
  esp_http_client_config_t cfg = {};
  cfg.url = url;
  cfg.timeout_ms = 10000;
  cfg.crt_bundle_attach = esp_crt_bundle_attach;
  cfg.user_agent = "EspTool-pogodynka7";
  cfg.buffer_size = 4096;
  cfg.buffer_size_tx = 2048;  // długi adres zapytania (domyślnie 512 B)
  esp_http_client_handle_t c = esp_http_client_init(&cfg);
  if (!c) return ESP_FAIL;
  esp_err_t err = esp_http_client_open(c, 0);
  if (err == ESP_OK) {
    esp_http_client_fetch_headers(c);
    int st = esp_http_client_get_status_code(c);
    if (st != 200) {
      ESP_LOGW(TAG, "HTTP %d: %s", st, url);
      err = ESP_FAIL;
    }
  }
  if (err == ESP_OK) {
    out.clear();
    char buf[1024];
    while (out.size() < max_bajtow) {
      int n = esp_http_client_read(c, buf, sizeof(buf));
      if (n <= 0) break;
      out.append(buf, n);
    }
  }
  esp_http_client_close(c);
  esp_http_client_cleanup(c);
  return err;
}

// zakres [poczatek, koniec) obiektu "klucz":{...} (bez zagnieżdżeń)
inline bool obiekt(const std::string &s, const char *klucz, size_t &a, size_t &b) {
  std::string k = std::string("\"") + klucz + "\":{";
  a = s.find(k);
  if (a == std::string::npos) return false;
  a += k.size();
  b = s.find('}', a);
  return b != std::string::npos;
}

inline float liczba(const std::string &s, size_t a, size_t b, const char *klucz) {
  std::string k = std::string("\"") + klucz + "\":";
  size_t i = s.find(k, a);
  if (i == std::string::npos || i >= b) return NAN;
  i += k.size();
  if (s.compare(i, 4, "null") == 0) return NAN;
  return strtof(s.c_str() + i, nullptr);
}

// tablica liczb "klucz":[1,2,null,...] -> out (null = NAN); zwraca liczbę elementów
inline int tablica(const std::string &s, size_t a, size_t b, const char *klucz, double *out, int max) {
  std::string k = std::string("\"") + klucz + "\":[";
  size_t i = s.find(k, a);
  if (i == std::string::npos || i >= b) return 0;
  i += k.size();
  int n = 0;
  const char *p = s.c_str() + i;
  while (*p && *p != ']' && n < max) {
    if (strncmp(p, "null", 4) == 0) {
      out[n++] = NAN;
      p += 4;
    } else {
      char *e;
      double v = strtod(p, &e);
      if (e == p) break;
      out[n++] = v;
      p = e;
    }
    if (*p == ',') p++;
  }
  return n;
}

inline std::string url_kod(const std::string &s) {
  std::string o;
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.') o += (char) c;
    else if (c == ' ') o += "%20";
    else {
      char b[4];
      snprintf(b, sizeof(b), "%%%02X", c);
      o += b;
    }
  }
  return o;
}

// =====================================================================
// Pobieranie
// =====================================================================
inline bool pobierz_pogode(Dane &d, std::string &opis_bledu) {
  char url[700];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,relative_humidity_2m,apparent_temperature,is_day,precipitation,"
           "weather_code,cloud_cover,pressure_msl,wind_speed_10m,wind_direction_10m,wind_gusts_10m"
           "&hourly=temperature_2m,precipitation_probability,precipitation,weather_code,is_day"
           "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_sum,"
           "precipitation_probability_max,sunrise,sunset,uv_index_max,wind_speed_10m_max"
           "&timezone=auto&forecast_days=7&timeformat=unixtime&wind_speed_unit=kmh",
           (double) szer, (double) dlug);
  std::string b;
  if (pobierz(url, b, 64 * 1024) != ESP_OK) {
    opis_bledu = "Brak polaczenia z open-meteo.com";
    return false;
  }
  size_t a, e;
  if (!obiekt(b, "current", a, e)) {
    opis_bledu = "Bledna odpowiedz serwera pogody";
    return false;
  }
  d.temp = liczba(b, a, e, "temperature_2m");
  d.wilg = liczba(b, a, e, "relative_humidity_2m");
  d.odcz = liczba(b, a, e, "apparent_temperature");
  d.opad = liczba(b, a, e, "precipitation");
  d.cisn = liczba(b, a, e, "pressure_msl");
  d.wiatr = liczba(b, a, e, "wind_speed_10m");
  d.porywy = liczba(b, a, e, "wind_gusts_10m");
  float v = liczba(b, a, e, "wind_direction_10m");
  d.kier = std::isnan(v) ? -1 : (int) v;
  v = liczba(b, a, e, "cloud_cover");
  d.chmury = std::isnan(v) ? -1 : (int) v;
  v = liczba(b, a, e, "weather_code");
  d.kod = std::isnan(v) ? -1 : (int) v;
  v = liczba(b, a, e, "is_day");
  d.dzien = std::isnan(v) ? 1 : (int) v;

  static double tmp[MAX_H];
  if (obiekt(b, "hourly", a, e)) {
    d.nh = tablica(b, a, e, "time", tmp, MAX_H);
    for (int i = 0; i < d.nh; i++) d.ht[i] = (time_t) tmp[i];
    int n = tablica(b, a, e, "temperature_2m", tmp, MAX_H);
    for (int i = 0; i < d.nh; i++) d.htemp[i] = i < n ? (float) tmp[i] : NAN;
    n = tablica(b, a, e, "precipitation_probability", tmp, MAX_H);
    for (int i = 0; i < d.nh; i++) d.hszansa[i] = (i < n && !std::isnan(tmp[i])) ? (int8_t) tmp[i] : -1;
    n = tablica(b, a, e, "precipitation", tmp, MAX_H);
    for (int i = 0; i < d.nh; i++) d.hopad[i] = i < n ? (float) tmp[i] : NAN;
    n = tablica(b, a, e, "weather_code", tmp, MAX_H);
    for (int i = 0; i < d.nh; i++) d.hkod[i] = (i < n && !std::isnan(tmp[i])) ? (int16_t) tmp[i] : -1;
    n = tablica(b, a, e, "is_day", tmp, MAX_H);
    for (int i = 0; i < d.nh; i++) d.hdzien[i] = (i < n && !std::isnan(tmp[i])) ? (uint8_t) tmp[i] : 1;
  }
  if (obiekt(b, "daily", a, e)) {
    d.nd = tablica(b, a, e, "time", tmp, MAX_D);
    for (int i = 0; i < d.nd; i++) d.dt[i] = (time_t) tmp[i];
    auto f = [&](const char *k, float *o) {
      int n = tablica(b, a, e, k, tmp, MAX_D);
      for (int i = 0; i < d.nd; i++) o[i] = i < n ? (float) tmp[i] : NAN;
    };
    auto t = [&](const char *k, time_t *o) {
      int n = tablica(b, a, e, k, tmp, MAX_D);
      for (int i = 0; i < d.nd; i++) o[i] = (i < n && !std::isnan(tmp[i])) ? (time_t) tmp[i] : 0;
    };
    auto c = [&](const char *k, int *o) {
      int n = tablica(b, a, e, k, tmp, MAX_D);
      for (int i = 0; i < d.nd; i++) o[i] = (i < n && !std::isnan(tmp[i])) ? (int) tmp[i] : -1;
    };
    f("temperature_2m_max", d.dmax);
    f("temperature_2m_min", d.dmin);
    f("precipitation_sum", d.dopad);
    f("uv_index_max", d.duv);
    f("wind_speed_10m_max", d.dwiatr);
    c("precipitation_probability_max", d.dszansa);
    c("weather_code", d.dkod);
    t("sunrise", d.wschod);
    t("sunset", d.zachod);
  }
  d.ok = !std::isnan(d.temp);
  if (!d.ok) opis_bledu = "Brak danych pogody";
  return d.ok;
}

inline bool pobierz_powietrze(Powietrze &p) {
  char url[300];
  snprintf(url, sizeof(url),
           "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.4f&longitude=%.4f"
           "&current=pm10,pm2_5,european_aqi&timezone=auto",
           (double) szer, (double) dlug);
  std::string b;
  if (pobierz(url, b, 8 * 1024) != ESP_OK) return false;
  size_t a, e;
  if (!obiekt(b, "current", a, e)) return false;
  p.pm25 = liczba(b, a, e, "pm2_5");
  p.pm10 = liczba(b, a, e, "pm10");
  p.aqi = liczba(b, a, e, "european_aqi");
  p.ok = !std::isnan(p.pm25) || !std::isnan(p.pm10);
  return p.ok;
}

inline void geokoduj(const std::string &nazwa) {
  std::string url = "https://geocoding-api.open-meteo.com/v1/search?count=1&language=pl&format=json&name=" +
                    url_kod(nazwa);
  std::string b;
  float la = NAN, lo = NAN;
  std::string wynik;
  if (pobierz(url.c_str(), b, 8 * 1024) != ESP_OK) {
    wynik = "Blad polaczenia z wyszukiwarka miejsc";
  } else {
    size_t r = b.find("\"results\":[");
    if (r == std::string::npos) {
      wynik = "Nie znaleziono: " + nazwa;
    } else {
      size_t e = b.find('}', r);
      la = liczba(b, r, e, "latitude");
      lo = liczba(b, r, e, "longitude");
      // nazwa + województwo/kraj dla pewności, że to ta miejscowość
      auto tekst = [&](const char *k) {
        std::string kk = std::string("\"") + k + "\":\"";
        size_t i = b.find(kk, r);
        if (i == std::string::npos || i > e) return std::string();
        i += kk.size();
        return b.substr(i, b.find('"', i) - i);
      };
      wynik = tekst("name");
      std::string w = tekst("admin1"), k = tekst("country");
      if (!w.empty()) wynik += ", " + w;
      if (!k.empty()) wynik += ", " + k;
      char wsp[48];
      snprintf(wsp, sizeof(wsp), " (%.2f, %.2f)", la, lo);
      wynik += wsp;
    }
  }
  std::lock_guard<std::mutex> l(mx);
  geo_szer = la;
  geo_dlug = lo;
  geo_wynik = wynik;
  geo_gotowe = true;
}

// =====================================================================
// Zadanie w tle
// =====================================================================
inline void zadanie(void *) {
  uint32_t ost_pog = 0, ost_pow = 0;
  bool bylo = false, bylo_pow = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(500));
    if (!wifi_ok) continue;
    if (geo_szukaj) {
      geo_szukaj = false;
      std::string n;
      {
        std::lock_guard<std::mutex> l(mx);
        n = geo_nazwa;
      }
      if (!n.empty()) geokoduj(n);
      continue;
    }
    uint32_t t = teraz_ms();
    bool teraz = odswiez_teraz;
    uint32_t okres = co_ile_min * 60000u;
    if (teraz || !bylo || t - ost_pog >= okres) {
      odswiez_teraz = false;
      static Dane &d = *nowe_dane();
      d = Dane();
      std::string e;
      bool ok = pobierz_pogode(d, e);
      d.pobrano = ::time(nullptr);
      ost_pog = t;
      if (!ok) ost_pog = t - okres + 60000u;  // błąd: ponów za minutę
      {
        std::lock_guard<std::mutex> l(mx);
        if (ok) {
          dane = d;
          blad.clear();
        } else {
          blad = e;
        }
      }
      bylo = bylo || ok;
      ESP_LOGI(TAG, ok ? "Pogoda pobrana: %.1f C, kod %d, %d godzin, %d dni" : "Blad pogody", d.temp, d.kod, d.nh,
               d.nd);
      if (teraz) ost_pow = 0, bylo_pow = false;
      wersja = wersja + 1;
    }
    if (!bylo_pow || t - ost_pow >= 30u * 60000u) {
      Powietrze p;
      bool ok = pobierz_powietrze(p);
      ost_pow = ok ? t : t - 30u * 60000u + 120000u;
      if (ok) {
        std::lock_guard<std::mutex> l(mx);
        powietrze = p;
      }
      bylo_pow = bylo_pow || ok;
      wersja = wersja + 1;
    }
  }
}

inline void start() {
  xTaskCreatePinnedToCore(zadanie, "pogoda", 10240, nullptr, 2, nullptr, 0);
}

// =====================================================================
// Opisy, ikony, kolory
// =====================================================================
inline const char *opis(int k) {
  switch (k) {
    case 0: return "Bezchmurnie";
    case 1: return "Przeważnie słonecznie";
    case 2: return "Częściowe zachmurzenie";
    case 3: return "Pochmurno";
    case 45: return "Mgła";
    case 48: return "Mgła osadzająca szadź";
    case 51: return "Lekka mżawka";
    case 53: return "Mżawka";
    case 55: return "Gęsta mżawka";
    case 56: case 57: return "Marznąca mżawka";
    case 61: return "Lekki deszcz";
    case 63: return "Deszcz";
    case 65: return "Ulewny deszcz";
    case 66: case 67: return "Marznący deszcz";
    case 71: return "Lekki śnieg";
    case 73: return "Śnieg";
    case 75: return "Intensywny śnieg";
    case 77: return "Ziarna śniegu";
    case 80: return "Przelotny deszcz";
    case 81: return "Przelotne opady deszczu";
    case 82: return "Gwałtowna ulewa";
    case 85: return "Przelotny śnieg";
    case 86: return "Intensywne opady śniegu";
    case 95: return "Burza";
    case 96: case 99: return "Burza z gradem";
    default: return "--";
  }
}

// ikony Material Design Icons (UTF-8)
#define IK_SLONCE "\U000F0599"
#define IK_KSIEZYC "\U000F0594"
#define IK_CZESC "\U000F0595"
#define IK_CZESC_NOC "\U000F0F31"
#define IK_CHMURY "\U000F0590"
#define IK_MGLA "\U000F0591"
#define IK_GRAD "\U000F0592"
#define IK_DESZCZ "\U000F0597"
#define IK_ULEWA "\U000F0596"
#define IK_SNIEG "\U000F0598"
#define IK_SNIEG_DESZCZ "\U000F067F"
#define IK_BURZA "\U000F067E"
#define IK_SNIEZYCA "\U000F0F36"
#define IK_PRZELOTNY "\U000F0F33"
#define IK_WIFI "\U000F05A9"
#define IK_WIFI_BRAK "\U000F05AA"

inline const char *ikona(int k, bool dzien = true) {
  if (k == 0) return dzien ? IK_SLONCE : IK_KSIEZYC;
  if (k == 1 || k == 2) return dzien ? IK_CZESC : IK_CZESC_NOC;
  if (k == 3) return IK_CHMURY;
  if (k == 45 || k == 48) return IK_MGLA;
  if (k >= 51 && k <= 55) return IK_DESZCZ;
  if (k == 56 || k == 57 || k == 66 || k == 67) return IK_SNIEG_DESZCZ;
  if (k == 61 || k == 63) return IK_DESZCZ;
  if (k == 65 || k == 82) return IK_ULEWA;
  if (k == 80 || k == 81) return dzien ? IK_PRZELOTNY : IK_DESZCZ;
  if (k == 71 || k == 73 || k == 77 || k == 85) return IK_SNIEG;
  if (k == 75 || k == 86) return IK_SNIEZYCA;
  if (k == 95) return IK_BURZA;
  if (k == 96 || k == 99) return IK_GRAD;
  return IK_CHMURY;
}

inline uint32_t kolor_ikony(int k, bool dzien = true) {
  if (k == 0) return dzien ? 0xFFC107 : 0xB0C4DE;
  if (k == 1 || k == 2) return dzien ? 0xFFD54F : 0xB0C4DE;
  if (k == 3 || k == 45 || k == 48) return 0xB0BEC5;
  if (k >= 51 && k <= 67) return 0x4FC3F7;
  if (k >= 80 && k <= 82) return 0x4FC3F7;
  if ((k >= 71 && k <= 77) || k == 85 || k == 86) return 0xFFFFFF;
  if (k >= 95) return 0xCE93D8;
  return 0xB0BEC5;
}

inline uint32_t kolor_temp(float t) {
  if (std::isnan(t)) return 0x8A949E;
  if (t <= -10) return 0x9FA8DA;
  if (t < 0) return 0x81D4FA;
  if (t < 10) return 0x80DEEA;
  if (t < 20) return 0xA5D6A7;
  if (t < 27) return 0xFFCC80;
  return 0xEF9A9A;
}

// PM2.5 wg progów GIOŚ (µg/m³)
inline uint32_t kolor_pm25(float v) {
  if (std::isnan(v)) return 0x8A949E;
  if (v <= 13) return 0x66BB6A;
  if (v <= 35) return 0xC0CA33;
  if (v <= 55) return 0xFFCA28;
  if (v <= 75) return 0xFF7043;
  if (v <= 110) return 0xE53935;
  return 0xAB47BC;
}
inline const char *opis_pm25(float v) {
  if (std::isnan(v)) return "";
  if (v <= 13) return "bardzo dobra";
  if (v <= 35) return "dobra";
  if (v <= 55) return "umiarkowana";
  if (v <= 75) return "dostateczna";
  if (v <= 110) return "zła";
  return "bardzo zła";
}

inline const char *kierunek(int st) {
  static const char *const K[] = {"Pn", "Pn-Wsch", "Wsch", "Pd-Wsch", "Pd", "Pd-Zach", "Zach", "Pn-Zach"};
  if (st < 0) return "";
  return K[((st + 22) % 360) / 45];
}

inline const char *const DNI[] = {"Niedziela", "Poniedziałek", "Wtorek", "Środa", "Czwartek", "Piątek", "Sobota"};
inline const char *const DNI_KR[] = {"Nd", "Pn", "Wt", "Śr", "Cz", "Pt", "So"};
inline const char *const MIES[] = {"stycznia", "lutego", "marca", "kwietnia", "maja", "czerwca",
                                   "lipca", "sierpnia", "września", "października", "listopada", "grudnia"};

// liczba z przecinkiem dziesiętnym: "-2,4"
inline std::string l1(float v) {
  if (std::isnan(v)) return "--";
  char b[16];
  snprintf(b, sizeof(b), "%.1f", v);
  for (char *p = b; *p; p++)
    if (*p == '.') *p = ',';
  if (strcmp(b, "-0,0") == 0) return "0,0";
  return b;
}
inline std::string l0(float v) {
  if (std::isnan(v)) return "--";
  char b[16];
  snprintf(b, sizeof(b), "%.0f", v);
  if (strcmp(b, "-0") == 0) return "0";
  return b;
}
inline std::string hhmm(time_t t) {
  if (t <= 0) return "--:--";
  struct tm tm;
  localtime_r(&t, &tm);
  char b[8];
  strftime(b, sizeof(b), "%H:%M", &tm);
  return b;
}

// =====================================================================
// Ekran (tworzony w C++, bo kafelków jest dużo)
// =====================================================================
struct Czcionki {
  const lv_font_t *f14, *f16, *f20, *f24, *f_zegar, *f_temp, *ik24, *ik40, *ik120;
};
inline Czcionki cz;

constexpr int KAF_H = 8;  // kafelki godzinowe
inline lv_obj_t *l_miejsce, *l_data, *l_zegar, *l_wifi;
inline lv_obj_t *l_ikona, *l_temp, *l_opis, *l_odcz, *l_akt;
inline lv_obj_t *d_wart[8], *d_nap[8];
inline lv_obj_t *h_tytul;
inline lv_obj_t *h_godz[KAF_H], *h_ik[KAF_H], *h_temp[KAF_H], *h_opad[KAF_H];
inline lv_obj_t *dz_kafel[MAX_D], *dz_nazwa[MAX_D], *dz_ik[MAX_D], *dz_temp[MAX_D], *dz_opad[MAX_D];
inline int wybrany_dzien = -1;
inline uint32_t wybrany_ms = 0;
inline volatile bool klik_naglowek = false;

constexpr uint32_t KOL_TLO = 0x0E141B, KOL_KARTA = 0x1A232D, KOL_WYBR = 0x2C4157, KOL_SZARY = 0x8A949E;

inline lv_obj_t *etykieta(lv_obj_t *r, const lv_font_t *f, uint32_t kolor, const char *t = "") {
  lv_obj_t *l = lv_label_create(r);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, lv_color_hex(kolor), 0);
  lv_label_set_text(l, t);
  return l;
}

inline lv_obj_t *karta(lv_obj_t *r, int x, int y, int w, int h) {
  lv_obj_t *k = lv_obj_create(r);
  lv_obj_set_pos(k, x, y);
  lv_obj_set_size(k, w, h);
  lv_obj_set_style_bg_color(k, lv_color_hex(KOL_KARTA), 0);
  lv_obj_set_style_radius(k, 12, 0);
  lv_obj_set_style_border_width(k, 0, 0);
  lv_obj_set_style_pad_all(k, 6, 0);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_SCROLLABLE);
  return k;
}

inline lv_obj_t *kolumna(lv_obj_t *r) {
  lv_obj_t *c = lv_obj_create(r);
  lv_obj_set_style_bg_opa(c, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(c, 0, 0);
  lv_obj_set_style_radius(c, 10, 0);
  lv_obj_set_style_pad_all(c, 2, 0);
  lv_obj_set_style_pad_row(c, 0, 0);
  lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_flex_align(c, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_flex_grow(c, 1);
  lv_obj_set_height(c, LV_PCT(100));
  lv_obj_remove_flag(c, LV_OBJ_FLAG_SCROLLABLE);
  return c;
}

inline void klik_dnia(lv_event_t *e) {
  int i = (int) (intptr_t) lv_event_get_user_data(e);
  wybrany_dzien = (wybrany_dzien == i) ? -1 : i;
  wybrany_ms = teraz_ms();
  wersja = wersja + 1;  // przerysuj
}
inline void klik_nagl(lv_event_t *) { klik_naglowek = true; }

inline void utworz(lv_obj_t *ekr) {
  lv_obj_set_style_bg_color(ekr, lv_color_hex(KOL_TLO), 0);
  lv_obj_set_style_pad_all(ekr, 0, 0);
  lv_obj_remove_flag(ekr, LV_OBJ_FLAG_SCROLLABLE);

  // --- nagłówek (klik = pobierz teraz) ---
  lv_obj_t *n = lv_obj_create(ekr);
  lv_obj_set_pos(n, 0, 0);
  lv_obj_set_size(n, 800, 50);
  lv_obj_set_style_bg_opa(n, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(n, 0, 0);
  lv_obj_set_style_pad_all(n, 0, 0);
  lv_obj_remove_flag(n, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(n, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(n, klik_nagl, LV_EVENT_CLICKED, nullptr);
  l_miejsce = etykieta(n, cz.f24, 0xFFFFFF, "--");
  lv_obj_align(l_miejsce, LV_ALIGN_LEFT_MID, 16, 0);
  lv_obj_set_width(l_miejsce, 260);
  lv_label_set_long_mode(l_miejsce, LV_LABEL_LONG_DOT);
  l_data = etykieta(n, cz.f20, 0xB0BEC5, "");
  lv_obj_align(l_data, LV_ALIGN_CENTER, 20, 0);
  l_wifi = etykieta(n, cz.ik24, KOL_SZARY, IK_WIFI_BRAK);
  lv_obj_align(l_wifi, LV_ALIGN_RIGHT_MID, -14, 0);
  l_zegar = etykieta(n, cz.f_zegar, 0xFFFFFF, "--:--");
  lv_obj_align(l_zegar, LV_ALIGN_RIGHT_MID, -50, 0);

  // --- teraz ---
  lv_obj_t *k = karta(ekr, 8, 52, 468, 184);
  l_ikona = etykieta(k, cz.ik120, 0xB0BEC5, IK_CHMURY);
  lv_obj_align(l_ikona, LV_ALIGN_LEFT_MID, 2, -6);
  l_temp = etykieta(k, cz.f_temp, 0xFFFFFF, "--");
  lv_obj_align(l_temp, LV_ALIGN_TOP_LEFT, 140, -6);
  l_opis = etykieta(k, cz.f24, 0xFFFFFF, "Pobieram pogodę...");
  lv_obj_set_width(l_opis, 316);
  lv_label_set_long_mode(l_opis, LV_LABEL_LONG_DOT);
  lv_obj_align(l_opis, LV_ALIGN_TOP_LEFT, 142, 100);
  l_odcz = etykieta(k, cz.f20, 0xB0BEC5, "");
  lv_obj_align(l_odcz, LV_ALIGN_TOP_LEFT, 142, 132);
  l_akt = etykieta(k, cz.f14, KOL_SZARY, "");
  lv_obj_align(l_akt, LV_ALIGN_BOTTOM_LEFT, 4, 0);

  // --- szczegóły: 2 kolumny x 4 wiersze ---
  static const char *const NAPISY[8] = {"Wilgotność", "Ciśnienie", "Wiatr", "Porywy",
                                        "Zachmurzenie", "Opad dziś", "Wschód / zachód", "Powietrze PM2,5"};
  lv_obj_t *s = karta(ekr, 484, 52, 308, 184);
  lv_obj_set_style_pad_left(s, 12, 0);
  for (int i = 0; i < 8; i++) {
    int x = (i % 2) * 150, y = (i / 2) * 44;
    lv_obj_t *c = etykieta(s, cz.f14, KOL_SZARY, NAPISY[i]);
    lv_obj_set_pos(c, x, y);
    d_nap[i] = c;
    d_wart[i] = etykieta(s, cz.f20, 0xFFFFFF, "--");
    lv_obj_set_pos(d_wart[i], x, y + 16);
    lv_obj_set_width(d_wart[i], 146);
    lv_label_set_long_mode(d_wart[i], LV_LABEL_LONG_CLIP);
  }

  // --- godziny ---
  lv_obj_t *h = karta(ekr, 8, 242, 784, 122);
  h_tytul = etykieta(h, cz.f14, KOL_SZARY, "Najbliższe godziny");
  lv_obj_set_pos(h_tytul, 8, 0);
  lv_obj_t *hr = lv_obj_create(h);
  lv_obj_set_style_bg_opa(hr, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(hr, 0, 0);
  lv_obj_set_style_pad_all(hr, 0, 0);
  lv_obj_set_pos(hr, 0, 16);
  lv_obj_set_size(hr, 772, 94);
  lv_obj_set_flex_flow(hr, LV_FLEX_FLOW_ROW);
  lv_obj_remove_flag(hr, LV_OBJ_FLAG_SCROLLABLE);
  for (int i = 0; i < KAF_H; i++) {
    lv_obj_t *c = kolumna(hr);
    h_godz[i] = etykieta(c, cz.f16, 0xB0BEC5, "--");
    h_ik[i] = etykieta(c, cz.ik40, 0xB0BEC5, "");
    h_temp[i] = etykieta(c, cz.f20, 0xFFFFFF, "");
    h_opad[i] = etykieta(c, cz.f14, 0x4FC3F7, "");
  }

  // --- dni (klik = godziny tego dnia) ---
  lv_obj_t *dz = karta(ekr, 8, 370, 784, 106);
  lv_obj_set_flex_flow(dz, LV_FLEX_FLOW_ROW);
  lv_obj_set_style_pad_column(dz, 4, 0);
  lv_obj_set_style_pad_all(dz, 3, 0);
  for (int i = 0; i < MAX_D; i++) {
    lv_obj_t *c = kolumna(dz);
    dz_kafel[i] = c;
    lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(c, klik_dnia, LV_EVENT_CLICKED, (void *) (intptr_t) i);
    lv_obj_set_style_bg_color(c, lv_color_hex(KOL_WYBR), 0);
    dz_nazwa[i] = etykieta(c, cz.f16, 0xB0BEC5, "--");
    dz_ik[i] = etykieta(c, cz.ik40, 0xB0BEC5, "");
    dz_temp[i] = etykieta(c, cz.f20, 0xFFFFFF, "");
    lv_label_set_recolor(dz_temp[i], true);
    dz_opad[i] = etykieta(c, cz.f14, 0x4FC3F7, "");
    lv_obj_add_flag(dz_nazwa[i], LV_OBJ_FLAG_EVENT_BUBBLE);
  }
}

inline void ustaw_kolor(lv_obj_t *o, uint32_t k) { lv_obj_set_style_text_color(o, lv_color_hex(k), 0); }

// zegar i data (co sekundę / co kilka sekund)
inline void odswiez_zegar(time_t teraz, bool czas_ok, bool wifi) {
  lv_label_set_text(l_wifi, wifi ? IK_WIFI : IK_WIFI_BRAK);
  ustaw_kolor(l_wifi, wifi ? 0x66BB6A : 0xE57373);
  if (!czas_ok) return;
  struct tm tm;
  localtime_r(&teraz, &tm);
  lv_label_set_text_fmt(l_zegar, "%02d:%02d", tm.tm_hour, tm.tm_min);
  lv_label_set_text_fmt(l_data, "%s, %d %s", DNI[tm.tm_wday], tm.tm_mday, MIES[tm.tm_mon]);
}

inline void odswiez(const std::string &miejsce, time_t teraz, bool czas_ok) {
  static Dane &d = *nowe_dane();
  Powietrze p;
  std::string e;
  {
    std::lock_guard<std::mutex> l(mx);
    d = dane;
    p = powietrze;
    e = blad;
  }
  lv_label_set_text(l_miejsce, miejsce.c_str());
  if (!d.ok) {
    lv_label_set_text(l_opis, e.empty() ? "Pobieram pogodę..." : e.c_str());
    return;
  }
  bool dz = d.dzien != 0;
  lv_label_set_text(l_ikona, ikona(d.kod, dz));
  ustaw_kolor(l_ikona, kolor_ikony(d.kod, dz));
  lv_label_set_text(l_temp, (l1(d.temp) + "°").c_str());
  ustaw_kolor(l_temp, kolor_temp(d.temp));
  lv_label_set_text(l_opis, opis(d.kod));
  std::string o = "Odczuwalna " + l0(d.odcz) + "°";
  if (d.nd > 0) o += "     max " + l0(d.dmax[0]) + "°  min " + l0(d.dmin[0]) + "°";
  lv_label_set_text(l_odcz, o.c_str());
  std::string a = "Aktualizacja " + hhmm(d.pobrano);
  if (!e.empty()) a += "  (" + e + ")";
  lv_label_set_text(l_akt, a.c_str());

  lv_label_set_text(d_wart[0], (l0(d.wilg) + " %").c_str());
  lv_label_set_text(d_wart[1], (l0(d.cisn) + " hPa").c_str());
  lv_label_set_text(d_wart[2], (l0(d.wiatr) + " km/h " + kierunek(d.kier)).c_str());
  lv_label_set_text(d_wart[3], (l0(d.porywy) + " km/h").c_str());
  lv_label_set_text(d_wart[4], d.chmury < 0 ? "--" : (std::to_string(d.chmury) + " %").c_str());
  lv_label_set_text(d_wart[5], d.nd > 0 ? (l1(d.dopad[0]) + " mm").c_str() : "--");
  lv_label_set_text(d_wart[6], d.nd > 0 ? (hhmm(d.wschod[0]) + " / " + hhmm(d.zachod[0])).c_str() : "--");
  // open-meteo przy braku danych potrafi zwrócić same zera
  bool pm_ok = p.ok && !(p.pm25 == 0.0f && (std::isnan(p.pm10) || p.pm10 == 0.0f));
  if (pm_ok) {
    lv_label_set_text(d_wart[7], (l0(p.pm25) + " µg/m³").c_str());
    ustaw_kolor(d_wart[7], kolor_pm25(p.pm25));
    lv_label_set_text(d_nap[7], (std::string("PM2,5: ") + opis_pm25(p.pm25)).c_str());
  } else {
    lv_label_set_text(d_wart[7], p.ok ? "brak danych" : "--");
    ustaw_kolor(d_wart[7], KOL_SZARY);
    lv_label_set_text(d_nap[7], "Powietrze PM2,5");
  }

  // godziny: najbliższe (od bieżącej godziny co 3 h) albo wybrany dzień (0, 3, ... 21)
  if (wybrany_dzien >= d.nd) wybrany_dzien = -1;
  int start = 0, krok = 3;
  if (wybrany_dzien < 0) {
    while (start + 1 < d.nh && d.ht[start + 1] <= teraz) start++;
    lv_label_set_text(h_tytul, "Najbliższe godziny  (dotknij dnia poniżej, aby zobaczyć jego godziny)");
  } else {
    time_t od = d.dt[wybrany_dzien];
    while (start < d.nh && d.ht[start] < od) start++;
    struct tm tm;
    localtime_r(&od, &tm);
    lv_label_set_text_fmt(h_tytul, "%s, %d %s  -  co 3 godziny  (dotknij dnia ponownie, aby wrócić)",
                          DNI[tm.tm_wday], tm.tm_mday, MIES[tm.tm_mon]);
  }
  for (int i = 0; i < KAF_H; i++) {
    int j = start + i * krok;
    if (j >= d.nh) {
      lv_label_set_text(h_godz[i], "");
      lv_label_set_text(h_ik[i], "");
      lv_label_set_text(h_temp[i], "");
      lv_label_set_text(h_opad[i], "");
      continue;
    }
    lv_label_set_text(h_godz[i], (wybrany_dzien < 0 && i == 0) ? "Teraz" : hhmm(d.ht[j]).c_str());
    lv_label_set_text(h_ik[i], ikona(d.hkod[j], d.hdzien[j]));
    ustaw_kolor(h_ik[i], kolor_ikony(d.hkod[j], d.hdzien[j]));
    lv_label_set_text(h_temp[i], (l0(d.htemp[j]) + "°").c_str());
    ustaw_kolor(h_temp[i], kolor_temp(d.htemp[j]));
    if (d.hszansa[j] > 0)
      lv_label_set_text(h_opad[i], (std::to_string(d.hszansa[j]) + "%" +
                                    (d.hopad[j] >= 0.1f ? "  " + l1(d.hopad[j]) : std::string())).c_str());
    else
      lv_label_set_text(h_opad[i], "");
  }

  for (int i = 0; i < MAX_D; i++) {
    lv_obj_set_style_bg_opa(dz_kafel[i], i == wybrany_dzien ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    if (i >= d.nd) {
      lv_label_set_text(dz_nazwa[i], "");
      lv_label_set_text(dz_ik[i], "");
      lv_label_set_text(dz_temp[i], "");
      lv_label_set_text(dz_opad[i], "");
      continue;
    }
    struct tm tm;
    localtime_r(&d.dt[i], &tm);
    if (i == 0) lv_label_set_text(dz_nazwa[i], "Dziś");
    else lv_label_set_text_fmt(dz_nazwa[i], "%s %d", DNI_KR[tm.tm_wday], tm.tm_mday);
    lv_label_set_text(dz_ik[i], ikona(d.dkod[i]));
    ustaw_kolor(dz_ik[i], kolor_ikony(d.dkod[i]));
    lv_label_set_text_fmt(dz_temp[i], "#%06X %s°# #%06X %s°#", (unsigned) kolor_temp(d.dmax[i]), l0(d.dmax[i]).c_str(),
                          (unsigned) kolor_temp(d.dmin[i]), l0(d.dmin[i]).c_str());
    if (d.dszansa[i] > 0 || d.dopad[i] >= 0.1f)
      lv_label_set_text(dz_opad[i], (std::to_string(std::max(d.dszansa[i], 0)) + "%  " + l1(d.dopad[i]) + " mm").c_str());
    else
      lv_label_set_text(dz_opad[i], "");
  }
}

}  // namespace pog7
