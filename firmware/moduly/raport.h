// =====================================================================
//  Raport dnia (v0.32): rano, o wybranej godzinie, jedno okno na wszystkich modułach
//
//  Układa go moduł kotła i wysyła jak wiadomość (wiadomosci.h): "OK" na jednym ekranie zamyka
//  okno wszędzie, "Później" wraca za 15 minut, a po 3 godzinach okno znika samo.
//  Np. "W nocy 2,9 kg wegla. Na dworze -6 st., dzis od -8 do -2, snieg. Dosyp do piatku (zostalo 38 kg)."
//  Sama logika. Test: narzedzia/test_raport.cpp
// =====================================================================
#pragma once
#include "jezyk.h"
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

namespace kolaj {

struct DaneRaportu {
  float noc_kg = NAN;               // NAN = brak danych
  float zostalo_kg = NAN, dni = NAN;  // dni = na ile starczy węgla
  float dwor = NAN, min = NAN, max = NAN;
  std::string niebo;
};

inline std::string rap_kg(float kg) {
  char t[16];
  snprintf(t, sizeof(t), kg < 10 ? "%.1f kg" : "%.0f kg", kg);
  for (char *c = t; *c; c++)
    if (*c == '.') *c = ',';
  return t;
}
inline int rap_st(float v) { return (int) lroundf(v); }

inline std::string raport_tekst(const DaneRaportu &d, time_t teraz) {
  static const char *const DO_DNIA[7] = {"niedzieli", "poniedzialku", "wtorku", "srody", "czwartku", "piatku", "soboty"};
  std::string s;
  char t[64];
  if (!std::isnan(d.noc_kg)) s += TL("W nocy ") + rap_kg(d.noc_kg) + TL(" wegla. ");
  if (!std::isnan(d.dwor)) {
    snprintf(t, sizeof(t), TL("Na dworze %d st."), rap_st(d.dwor));
    s += t;
    if (!std::isnan(d.min) && !std::isnan(d.max)) {
      snprintf(t, sizeof(t), TL(", dzis od %d do %d"), rap_st(d.min), rap_st(d.max));
      s += t;
    }
    if (!d.niebo.empty()) s += ", " + d.niebo;
    s += s.back() == '.' ? " " : ". ";
  }
  if (!std::isnan(d.dni)) {
    const std::string ile = std::isnan(d.zostalo_kg) ? "" : TL(" (zostalo ") + rap_kg(d.zostalo_kg) + ")";
    // dosypać trzeba pół dnia wcześniej, niż się skończy
    const time_t kiedy = teraz + (time_t) ((d.dni - 0.5f) * 86400);
    struct tm a, b;
    localtime_r(&teraz, &a);
    localtime_r(&kiedy, &b);
    if (d.dni > 6.4f) {
      snprintf(t, sizeof(t), TL("Wegla na %d dni"), (int) d.dni);
      s += t;
    } else if (d.dni <= 0.5f || (a.tm_yday == b.tm_yday && a.tm_year == b.tm_year)) {
      s += TL("Dosyp wegla dzis");
    } else {
      s += std::string(TL("Dosyp do ")) + TL(DO_DNIA[b.tm_wday % 7]);
    }
    s += ile + ".";
  }
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s;
}

struct RaportUst {
  uint32_t magic;
  uint8_t godz, rez;   // godzina, 0 = wyłączony
  uint16_t rok_dnia;   // dzień roku ostatniego raportu + 1 (po restarcie bez powtórki)
};

class Raport {
 public:
  static const uint32_t MAGIC = 0x52415031;  // "RAP1"
  static const int OKNO_H = 3;               // moduł włączony później niż 3 godziny po czasie już nie wysyła
  RaportUst u{MAGIC, 7, 0, 0};
  int zmiana = 0;                            // za ile sekund zapisać ustawienia

  bool pora(time_t teraz) const {
    if (!u.godz || teraz < 1600000000) return false;
    struct tm a;
    localtime_r(&teraz, &a);
    return a.tm_hour >= u.godz && a.tm_hour < u.godz + OKNO_H && u.rok_dnia != a.tm_yday + 1;
  }
  void wyslany(time_t teraz) {
    struct tm a;
    localtime_r(&teraz, &a);
    u.rok_dnia = a.tm_yday + 1;
    zmiana = 1;
  }
};
inline Raport raport;

}  // namespace kolaj
