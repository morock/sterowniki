// =====================================================================
//  EspTool 2,8" - rola Akwarium: temperatury z DS18B20, zakres i ostrzeżenia
//
//  Każdy czujnik DS ma nazwę z listy w ustawieniach. Czujniki nazwane "Akwarium..."
//  są pilnowane: poza zakresem min-max przez 2 minuty albo bez odczytu przez 5 minut
//  = ostrzeżenie (Dziennik, pasek stanu, pozostałe moduły).
//  Moduł tylko mierzy i ostrzega - grzałka ma mieć własny termostat.
//
//  Ta sama struktura AkwDane idzie przez sieć do modułów, które pokazują akwarium.
// =====================================================================
#pragma once
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include "jezyk.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "historia.h"
#include "kociol.h"

namespace kolaj {

static const int AKW_GODZ = 168;  // historia do wykresu: 7 dni
static const int16_t AKW_BRAK = INT16_MIN;

struct AkwCzujnik {
  char nazwa[14];
  uint8_t jest;      // czujnik był widziany
  uint8_t pilnowany;
  uint8_t alarm;     // 0 nie, 1 za zimno, 2 za ciepło, 3 brak odczytu
  uint8_t rez;
  float t, tmin, tmax, trend;  // teraz, min i max dziś, zmiana na godzinę
};
struct AkwDane {
  AkwCzujnik c[4];
  float pow_t, pow_h;  // powietrze (DHT na IO22)
  float prog_min, prog_max;
};
static const int AKW_NAZW = 12;
static const char *const AKW_NAZWY[AKW_NAZW] = {"-", "DS1", "DS2", "DS3", "DS4", "Akwarium", "Akwarium 2", "Filtr", "Pokrywa", "Pokoj", "Piwnica", "Dwor"};
struct AkwUst {
  uint32_t magic;
  uint8_t nazwa[4];  // numer w AKW_NAZWY
  float min, max;
};
struct AkwHist {
  int32_t ost;           // numer ostatniej godziny (czas lokalny, jak w wykresach kotła)
  int32_t czujnik;
  int16_t t[AKW_GODZ];   // średnie x100, [AKW_GODZ - 1] = bieżąca godzina
};

// numer godziny w czasie lokalnym: dni od 1970 * 24 + godzina
inline int32_t godzina_lokalna(time_t t) {
  struct tm a;
  localtime_r(&t, &a);
  return dni_od_1970(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday) * 24 + a.tm_hour;
}

// średnie godzinowe czujnika (numer jak w historii Pogodynki) do wykresu
inline void historia_do_wykresu(int czujnik, int punkt, time_t teraz, AkwHist &x) {
  x.ost = godzina_lokalna(teraz);
  x.czujnik = punkt;
  const uint32_t ge = teraz / 3600;
  for (int i = 0; i < AKW_GODZ; i++) {
    uint32_t g = ge - (AKW_GODZ - 1 - i);
    auto w = czujnik < 0 ? pogoda::Wynik{} : pogoda::historia.zapytaj(czujnik, g, g + 1);
    x.t[i] = w.t_ok ? (int16_t) lroundf(w.tavg * 100) : AKW_BRAK;
  }
}

class Akwarium {
 public:
  AkwDane d{};
  AkwHist h{};
  std::function<void(Kat, const std::string &)> log;

  AkwUst u{};

  // domyslne: nazwy czujników przy pierwszym starcie
  void wczytaj(const char *const *domyslne) {
    nvs_handle_t h;
    size_t rozm = sizeof(u);
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_akw", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "ust", &u, &rozm) == ESP_OK && rozm == sizeof(u) && u.magic == MAGIC;
      nvs_close(h);
    }
    for (auto &n : u.nazwa) ok &= n < AKW_NAZW;
    if (ok) return;
    u.magic = MAGIC;
    u.min = 23;
    u.max = 28;
    for (int i = 0; i < 4; i++) {
      u.nazwa[i] = 1 + i;
      for (int j = 0; j < AKW_NAZW; j++)
        if (strcmp(domyslne[i], AKW_NAZWY[j]) == 0) u.nazwa[i] = j;
    }
  }
  void zmien() { zapis_za_ = 10; }  // zapis 10 s po ostatniej zmianie

  void init() {
    for (auto &c : d.c) c.t = c.tmin = c.tmax = c.trend = NAN;
    d.pow_t = d.pow_h = NAN;
    h.czujnik = -1;
  }

  // co sekundę w module akwarium; nazwa "-" = czujnik pominięty
  void tick(const float *t, time_t teraz, bool czas_ok) {
    if (zapis_za_ && --zapis_za_ == 0) zapisz_();
    d.prog_min = u.min;
    d.prog_max = u.max;
    for (int i = 0; i < 4; i++) {
      AkwCzujnik &c = d.c[i];
      const char *nazwa = AKW_NAZWY[u.nazwa[i]];
      strncpy(c.nazwa, nazwa, sizeof(c.nazwa) - 1);
      c.t = t[i];
      if (!std::isnan(t[i])) c.jest = 1;
      if (u.nazwa[i] == 0) c.jest = 0;
      c.pilnowany = strncmp(nazwa, "Akwarium", 8) == 0;
      c.trend = pogoda::trendy.zmiana(pogoda::DS_PIERWSZY + i, false);
      if (czas_ok && licznik_ % 10 == 0 && c.jest) {
        auto w = pogoda::historia.dzis(pogoda::DS_PIERWSZY + i, teraz);
        c.tmin = w.t_ok ? w.tmin : NAN;
        c.tmax = w.t_ok ? w.tmax : NAN;
      }
      alarm_(i);
    }
    licznik_++;
  }

  static std::string opis_alarmu(const AkwCzujnik &c) {
    if (c.alarm == 3) return std::string(TL(c.nazwa)) + TL(": brak odczytu");
    return esphome::str_sprintf("%s %.1f° - za %s", TL(c.nazwa), c.t, c.alarm == 1 ? TL("zimno") : TL("cieplo"));
  }
  bool alarm() const {
    for (const auto &c : d.c)
      if (c.jest && c.alarm) return true;
    return false;
  }
  // krótki opis na listę modułów: ostrzeżenie albo temperatury pilnowanych czujników
  std::string skrot() const {
    for (const auto &c : d.c)
      if (c.jest && c.alarm) return opis_alarmu(c);
    std::string t;
    for (int proba = 0; proba < 2 && t.empty(); proba++)
      for (const auto &c : d.c)
        if (c.jest && (c.pilnowany || proba) && !std::isnan(c.t) && t.size() < 24)
          t += esphome::str_sprintf("%s%s %.1f°", t.empty() ? "" : ", ", proba ? TL(c.nazwa) : TL("woda"), c.t);
    return t.empty() ? std::string(TL("brak czujnikow")) : t;
  }

 private:
  void alarm_(int i) {
    AkwCzujnik &c = d.c[i];
    uint8_t teraz = 0;
    if (c.jest && c.pilnowany) {
      // powrót do normy dopiero 0,2 stopnia w głąb zakresu
      float z = c.alarm == 1 || c.alarm == 2 ? 0.2f : 0.0f;
      if (std::isnan(c.t)) teraz = 3;
      else if (c.t < d.prog_min + z) teraz = 1;
      else if (c.t > d.prog_max - z) teraz = 2;
    }
    if (teraz == c.alarm) {
      od_[i] = 0;
      return;
    }
    if (++od_[i] < (teraz == 3 ? 300 : 120)) return;
    od_[i] = 0;
    c.alarm = teraz;
    if (log) log(teraz ? K_ALARM : K_OK, teraz ? opis_alarmu(c) : std::string(TL(c.nazwa)) + TL(": temperatura w normie"));
  }
  static const uint32_t MAGIC = 0x414B5731;  // "AKW1"
  void zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_akw", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "ust", &u, sizeof(u));
    nvs_commit(h);
    nvs_close(h);
  }
  int zapis_za_ = 0;
  uint32_t licznik_ = 0;
  int od_[4] = {};
};
inline Akwarium akw;

}  // namespace kolaj
