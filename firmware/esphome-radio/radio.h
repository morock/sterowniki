// EspTool - Radio internetowe: lista stacji i lista na ekranie (LVGL)
//
// Stacje: tylko strumienie MP3 (dekoder ESPHome nie obsługuje AAC ani HLS).
// Nazwy bez polskich znaków (wbudowana czcionka ekranu ich nie ma).
// Kolejność MUSI być taka sama jak opcje listy "Stacja" w radio.yaml.
#pragma once
#include <functional>
#include <string>
#include "lvgl.h"
#include "esp_system.h"

namespace radio {

struct Stacja {
  const char *nazwa;
  const char *url;
};

inline const Stacja STACJE[] = {
    {"RMF FM", "http://31.192.216.8/rmf_fm"},
    {"RMF Classic", "http://rmfstream1.interia.pl:8000/rmf_classic"},
    {"RMF Polski Rock", "http://195.150.20.9/rmf_polski_rock"},
    {"Radio ZET", "http://zet-net-01.cdn.eurozet.pl:8400/"},
    {"Antyradio", "https://an.cdn.eurozet.pl/ant-web.mp3"},
    {"Chillizet", "https://ch.cdn.eurozet.pl/chi-net.mp3"},
    {"Radio Plus", "https://pl02.cdn.eurozet.pl/plu-waw.mp3"},
    {"Zlote Przeboje", "https://radiostream.pl/tuba8904-1.mp3"},
    {"VOX FM", "http://ic2.smcdn.pl/3990-1.mp3"},
    {"Eska Warszawa", "https://waw.ic.smcdn.pl/2380-1.mp3"},
    {"Nowy Swiat", "https://stream.rcs.revma.com/ypqt40u0x1zuv"},
    {"Radio Krakow", "http://stream3.nadaje.com:9116/radiokrakow"},
};
inline constexpr int LICZBA = sizeof(STACJE) / sizeof(STACJE[0]);

inline int popraw(int i) {
  if (i < 0) return LICZBA - 1;
  if (i >= LICZBA) return 0;
  return i;
}

// Ustawiane w radio.yaml (tam jest dostęp do id(...))
inline std::function<void(int)> wybrano;

inline lv_obj_t *przyciski[LICZBA] = {};

inline void klik_cb(lv_event_t *e) {
  int i = (int) (intptr_t) lv_event_get_user_data(e);
  if (wybrano) wybrano(i);
}

// Lista stacji: przycisk na całą szerokość dla każdej stacji
inline void utworz_liste(lv_obj_t *lista) {
  for (int i = 0; i < LICZBA; i++) {
    lv_obj_t *b = lv_button_create(lista);
    lv_obj_set_width(b, lv_pct(100));
    lv_obj_set_height(b, 44);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x1E2630), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(0x2C3846), LV_STATE_PRESSED);
    lv_obj_set_style_border_color(b, lv_color_hex(0x4FC3F7), 0);
    lv_obj_set_style_border_width(b, 0, 0);
    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text_fmt(l, "%2d   %s", i + 1, STACJE[i].nazwa);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_18, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(0xFFFFFF), 0);
    lv_obj_align(l, LV_ALIGN_LEFT_MID, 4, 0);
    lv_obj_add_event_cb(b, klik_cb, LV_EVENT_CLICKED, (void *) (intptr_t) i);
    przyciski[i] = b;
  }
}

// Podświetlenie bieżącej stacji na liście (ramka)
inline void zaznacz(int akt, bool przewin) {
  for (int i = 0; i < LICZBA; i++) {
    if (!przyciski[i]) continue;
    lv_obj_set_style_border_width(przyciski[i], i == akt ? 2 : 0, 0);
  }
  if (przewin && akt >= 0 && akt < LICZBA && przyciski[akt])
    lv_obj_scroll_to_view(przyciski[akt], LV_ANIM_ON);
}

// Wykrywanie ładowania z przebiegu napięcia baterii (płytka nie ma
// sygnału "ładuje" do procesora - układ ładowania steruje tylko diodami).
// Próbka co 30 s, okno 10 próbek (5 min):
//  - napięcie wzrosło o >= 30 mV względem minimum z okna -> ładowanie,
//  - nagły spadek o >= 60 mV (odłączenie ładowarki) -> koniec ładowania od razu,
//  - pełna bateria (>= 4,15 V, napięcie stoi) -> "pełna", bez błyskawicy.
struct Ladowanie {
  static constexpr int N = 10;
  float v[N];
  int n = 0, poz = 0;
  bool laduje = false;
  float ostatnie = NAN;

  void probka(float x) {
    if (x != x || x < 2.5f) {  // brak baterii
      laduje = false;
      n = 0;
      ostatnie = NAN;
      return;
    }
    if (ostatnie == ostatnie && x < ostatnie - 0.06f) {
      // nagły spadek = odłączona ładowarka; zaczynamy okno od nowa
      laduje = false;
      n = 0;
    }
    ostatnie = x;
    v[poz] = x;
    poz = (poz + 1) % N;
    if (n < N) n++;
    float mn = x;
    for (int i = 0; i < n; i++)
      if (v[i] < mn) mn = v[i];
    if (x - mn >= 0.03f) laduje = true;
    else if (n >= N && x - mn < 0.01f) laduje = false;  // 5 min bez wzrostu
  }
};
inline Ladowanie ladowanie;

// Bateria Li-Ion: napięcie -> procent (przybliżenie)
inline float bateria_proc(float v) {
  if (v != v || v < 2.5f) return NAN;  // brak baterii / NaN
  float p = (v - 3.3f) / (4.15f - 3.3f) * 100.0f;
  if (p < 0) p = 0;
  if (p > 100) p = 100;
  return p;
}

// Dlaczego moduł wystartował (np. zanik zasilania przy odłączeniu USB)
inline std::string przyczyna_startu() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "wlaczenie zasilania";
    case ESP_RST_BROWNOUT: return "spadek napiecia (brownout)";
    case ESP_RST_SW: return "restart programowy";
    case ESP_RST_PANIC: return "blad programu";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_EXT: return "przycisk RST";
    case ESP_RST_DEEPSLEEP: return "wybudzenie";
    case ESP_RST_USB: return "USB";
    default: return "inna";
  }
}

}  // namespace radio
