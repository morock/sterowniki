// Bociek – rysowanie na T-Display (240x135). Wykres sygnału i lista sieci z Miernika Wi-Fi.
// Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>
#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esp_wifi.h"
#include "akumulator.h"
#include "siec.h"
#include "wiadomosci.h"

namespace tek {
using esphome::Color;
using esphome::display::Display;
using esphome::display::TextAlign;
using Font = esphome::font::Font;

static const Color SZARY(0x8F, 0xA0, 0xB3), CIEMNY(0x2A, 0x33, 0x3D), ZIELONY(0x63, 0xD3, 0x91), ZOLTY(0xFF, 0xD8, 0x4D);
static const Color POMARANCZ(0xFF, 0xB8, 0x6B), CZERWONY(0xFF, 0x5C, 0x5C), NIEBIESKI(0x6B, 0xC8, 0xFF);
static const int STRON = 11;

inline bool polaczony() { return esphome::wifi::global_wifi_component->is_connected(); }
inline int sygnal() { return polaczony() ? esphome::wifi::global_wifi_component->wifi_rssi() : 0; }
inline Color sygnal_kolor(int r) { return r >= -60 ? ZIELONY : r >= -70 ? ZOLTY : r >= -80 ? POMARANCZ : CZERWONY; }
inline const char *sygnal_opis(int r) {
  return r >= -55 ? "bardzo dobry" : r >= -65 ? "dobry" : r >= -72 ? "wystarczy" : r >= -80 ? "słaby" : "za słaby";
}

// pasek u góry: tytuł, numer strony, bateria, sygnał
inline void pasek(Display &it, Font *f, const char *tytul, int nr) {
  it.filled_rectangle(0, 0, 240, 20, CIEMNY);
  it.printf(4, 2, f, SZARY, "%s  %d/%d", tytul, nr, STRON);
  if (br.usb) it.print(208, 2, f, ZOLTY, TextAlign::TOP_RIGHT, "USB");
  else if (br.voc > 0) {
    const float p = m_bat_procent();
    it.printf(208, 2, f, p > 40 ? ZIELONY : p > 15 ? ZOLTY : CZERWONY, TextAlign::TOP_RIGHT, "%.0f%%", p);
  }
  const int r = sygnal(), n = !polaczony() ? 0 : r >= -55 ? 4 : r >= -65 ? 3 : r >= -75 ? 2 : 1;
  for (int i = 0; i < 4; i++) it.filled_rectangle(216 + i * 5, 17 - 3 - i * 3, 3, 3 + i * 3, i < n ? Color::WHITE : Color(0x45, 0x50, 0x5C));
  if (!polaczony()) it.line(214, 16, 236, 4, CZERWONY);
}

// ---- sygnał Wi-Fi: próbka co sekundę, 2 minuty ----
static const int PROBEK = 120;
static int8_t rssi_h[PROBEK];
static int rssi_n = 0, rssi_min = 0, rssi_max = 0;
inline void rssi_zeruj() { rssi_n = rssi_min = rssi_max = 0; }
inline void rssi_dodaj() {
  if (!polaczony()) return;
  const int r = sygnal();
  if (rssi_n == PROBEK) memmove(rssi_h, rssi_h + 1, PROBEK - 1), rssi_n--;
  rssi_h[rssi_n++] = (int8_t) r;
  if (!rssi_min || r < rssi_min) rssi_min = r;
  if (!rssi_max || r > rssi_max) rssi_max = r;
}
inline void wykres_rssi(Display &it, int x, int y, int w, int h) {
  it.rectangle(x, y, w, h, CIEMNY);
  int px = -1, py = 0;
  for (int i = 0; i < rssi_n; i++) {
    const int r = std::max(-95, std::min(-35, (int) rssi_h[i]));
    const int xx = x + w - 2 - (rssi_n - 1 - i) * (w - 3) / (PROBEK - 1), yy = y + h - 2 - (r + 95) * (h - 3) / 60;
    if (px >= 0) it.line(px, py, xx, yy, sygnal_kolor(r));
    px = xx, py = yy;
  }
}

// ---- temperatura głównego czujnika, 24 godziny ----
inline void wykres_24h(Display &it, Font *f, int x, int y, int w, int h) {
  siec::Czujniki c;
  siec::moduly.czujniki(c);
  int lo = 9999, hi = -9999;
  for (int16_t v : c.hist)
    if (v != siec::BRAK) lo = std::min(lo, (int) v), hi = std::max(hi, (int) v);
  if (lo > hi) {
    it.print(x + w / 2, y + h / 2 - 8, f, SZARY, TextAlign::TOP_CENTER, c.glowny < 0 ? "Podłącz czujnik" : "Zbieram dane...");
    return;
  }
  it.printf(4, 22, f, NIEBIESKI, "%s  %.1f°", c.c[c.glowny].n, c.c[c.glowny].t / 10.0f);
  it.printf(236, 22, f, SZARY, TextAlign::TOP_RIGHT, "%.1f do %.1f°", lo / 10.0f, hi / 10.0f);
  if (hi - lo < 20) lo -= (20 - hi + lo) / 2, hi = lo + 20;  // najmniej 2 stopnie na wysokość
  it.rectangle(x, y, w, h, CIEMNY);
  int px = -1, py = 0;
  for (int i = 0; i < 24; i++) {
    if (c.hist[i] == siec::BRAK) {
      px = -1;
      continue;
    }
    const int xx = x + 3 + i * (w - 7) / 23, yy = y + h - 4 - (c.hist[i] - lo) * (h - 8) / (hi - lo);
    if (px >= 0) it.line(px, py, xx, yy, POMARANCZ);
    it.filled_rectangle(xx - 1, yy - 1, 3, 3, POMARANCZ);
    px = xx, py = yy;
  }
  it.print(x, y + h + 1, f, SZARY, "-24 h");
  it.print(x + w, y + h + 1, f, SZARY, TextAlign::TOP_RIGHT, "teraz");
}

// ---- sieci w pobliżu ----
struct Siec {
  char ssid[33];
  int rssi, kanal;
};
static Siec sieci[6];
static int sieci_n = 0;
static uint32_t skan_od = 0;
inline void sieci_szukaj() {  // co 12 s, tylko gdy strona jest na ekranie
  if (skan_od) {
    const auto &w = esphome::wifi::global_wifi_component->get_scan_result();
    Siec n[6];
    int ile = 0;
    for (const auto &r : w) {
      Siec s = {};
      strncpy(s.ssid, r.get_ssid().c_str(), 32);
      s.rssi = r.get_rssi();
      s.kanal = r.get_channel();
      if (!s.ssid[0]) continue;
      bool byla = false;
      for (int i = 0; i < ile; i++) byla |= !strcmp(n[i].ssid, s.ssid);
      if (byla) continue;
      int p = ile;
      for (; p > 0 && n[p - 1].rssi < s.rssi; p--)
        if (p < 6) n[p] = n[p - 1];
      if (p < 6) n[p] = s, ile = std::min(6, ile + 1);
    }
    if (ile) std::copy(n, n + ile, sieci), sieci_n = ile;
  }
  if (!polaczony() || (skan_od && esphome::millis() - skan_od < 12000)) return;
  wifi_scan_config_t c = {};
  c.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  c.scan_time.active.min = 60;
  c.scan_time.active.max = 120;
  if (esp_wifi_scan_start(&c, false) == ESP_OK) skan_od = esphome::millis() | 1;
}

// ---- akumulator (z Miernika Wi-Fi) ----
// Wykres napięcia baterii: ostatnie 6, 24 albo 48 godzin, także z czasu uśpienia
static int m_zakres = 1;
static const int M_ZAKRESY[3] = {6, 24, 48};
inline void m_wykres_bat(Display &it, Font *f, int x, int y, int w, int h) {
  const int godz = M_ZAKRESY[m_zakres], n = godz * 12;
  const Color siatka(0x50, 0x5C, 0x68);
  it.rectangle(x, y, w, h, CIEMNY);
  // skala pionowa dopasowana do danych
  float lo = 9, hi = 0;
  for (int i = 0; i < std::min(n, (int) br.ile); i++) {
    uint16_t s = br.h[(br.poz - 1 - i + 2 * H_ILE) % H_ILE] & 0x1FFF;
    if (!s) continue;
    lo = std::min(lo, s / 1000.0f);
    hi = std::max(hi, s / 1000.0f);
  }
  if (hi == 0) {
    it.print(x + w / 2, y + h / 2, f, SZARY, TextAlign::CENTER, "Zbieram pomiary (co 5 min)");
    return;
  }
  lo = floorf(lo * 10 - 0.2f) / 10;
  hi = ceilf(hi * 10 + 0.2f) / 10;
  auto yy = [&](float v) { return y + h - 2 - (int) lroundf((v - lo) / (hi - lo) * (h - 3)); };
  for (int d = (int) lroundf(lo * 10); d <= (int) lroundf(hi * 10); d++)
    if (hi - lo < 0.45f || d % 2 == 0)
      for (int xx = x + 1; xx < x + w - 1; xx += 4) it.draw_pixel_at(xx, yy(d / 10.0f), siatka);
  for (int k = 1; k < 6; k++)
    for (int q = y + 1; q < y + h - 1; q += 4) it.draw_pixel_at(x + k * w / 6, q, siatka);
  int px = -1, py = -1;
  for (int i = std::min(n, (int) br.ile) - 1; i >= 0; i--) {
    uint16_t s = br.h[(br.poz - 1 - i + 2 * H_ILE) % H_ILE];
    if (!(s & 0x1FFF)) { px = -1; continue; }
    int xx = x + w - 2 - i * (w - 3) / (n - 1), q = yy((s & 0x1FFF) / 1000.0f);
    uint8_t t = s >> 13;
    Color k = t == T_USB ? ZOLTY : (t == T_SEN ? NIEBIESKI : (t == T_EKRAN ? ZIELONY : POMARANCZ));
    if (px < 0) {
      it.draw_pixel_at(xx, q, k);
    } else {
      it.line(px, py, xx, q, k);
      it.line(px, py + 1, xx, q + 1, k);
    }
    px = xx;
    py = q;
  }
  it.printf(x + 3, y + 1, f, SZARY, "%.1f V", hi);
  it.printf(x + 3, y + h - 17, f, SZARY, "%.1f V", lo);
  it.printf(x + w - 3, y + 1, f, SZARY, TextAlign::TOP_RIGHT, "%d h", godz);
}

// Słupki nauki: ile mAh jest w każdym odcinku napięcia (zielone = zmierzone)
inline void m_wykres_nauki(Display &it, Font *f, int x, int y, int w, int h) {
  float naj = 1, s = m_skala();
  auto ile = [&](int i) { return br.n.razy[i] ? br.n.mah[i] : m_odc_domyslny(i) * s; };
  for (int i = 0; i < B_ODC; i++) naj = std::max(naj, ile(i));
  int sz = w / B_ODC;
  for (int i = 0; i < B_ODC; i++) {
    int sl = std::max(1, (int) (ile(i) / naj * (h - 18)));
    Color k = br.n.razy[i] ? ZIELONY : Color(0x45, 0x50, 0x5C);
    if (!br.usb && br.odc == i) k = ZOLTY;  // ten odcinek mierzymy teraz
    it.filled_rectangle(x + i * sz, y + h - 17 - sl, sz - 2, sl, k);
  }
  it.print(x, y + h - 16, f, SZARY, "3.3 V");
  it.print(x + w / 2, y + h - 16, f, SZARY, TextAlign::TOP_CENTER, "napięcie");
  it.print(x + w - 1, y + h - 16, f, SZARY, TextAlign::TOP_RIGHT, "4.2 V");
}

// --- sterownik ekranu ST7789: uśpienie samego wyświetlacza ---
template<typename T> struct MLcd : public T {
  static void cmd(T *t, uint8_t c) { static_cast<MLcd *>(t)->write_command_(c); }
};
static bool m_lcd_spi = false;
static uint32_t m_lcd_ost = 0;
template<typename T> inline void m_lcd(T *t, bool wl) {
  if (!t->is_ready() || m_lcd_spi == !wl) return;  // przed startem wyświetlacza nie ma czego usypiać
  uint32_t od = esphome::millis() - m_lcd_ost;
  if (od < 125) esphome::delay(125 - od);  // ST7789 wymaga 120 ms między uśpieniem a obudzeniem
  if (wl) {
    MLcd<T>::cmd(t, 0x11);
    esphome::delay(6);
    MLcd<T>::cmd(t, 0x29);
  } else {
    MLcd<T>::cmd(t, 0x28);
    MLcd<T>::cmd(t, 0x10);
  }
  m_lcd_spi = !wl;
  m_lcd_ost = esphome::millis();
}

// tekst po n znaków w linii, po m linii naraz; dłuższy przewija się
inline void tekst(Display &it, Font *f, Color k, const std::string &t, int y, size_t n, size_t m) {
  const auto l = siec::zawin(t, n);
  const size_t kart = (l.size() + m - 1) / m, nr = kart ? esphome::millis() / 4000 % kart : 0;
  for (size_t i = 0; i < m && nr * m + i < l.size(); i++) it.print(6, y + i * 20, f, k, l[nr * m + i].c_str());
}
}  // namespace tek
