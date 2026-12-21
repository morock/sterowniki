// Bociek – Miernik Wi-Fi (LilyGO T-Display): rysowanie i pomocnicze funkcje.
// Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
#pragma once
#include <cmath>
#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"
#include "esphome/components/wifi/scan_list.h"
#include "esphome/components/wifi/wifi_component.h"
#include "esp_wifi.h"
#include "bateria.h"
#include "dom.h"

using esphome::Color;
using esphome::display::Display;
using esphome::display::TextAlign;

static const Color M_SZARY(0x8F, 0xA0, 0xB3);
static const Color M_CIEMNY(0x2A, 0x33, 0x3D);
static const Color M_ZIELONY(0x63, 0xD3, 0x91);
static const Color M_ZOLTY(0xFF, 0xD8, 0x4D);
static const Color M_POMARANCZ(0xFF, 0xB8, 0x6B);
static const Color M_CZERWONY(0xFF, 0x5C, 0x5C);
static const Color M_NIEBIESKI(0x6B, 0xC8, 0xFF);

// Historia sygnału Wi-Fi (próbki co 1 s)
static const int M_HIST = 120;
static int8_t m_rssi_hist[M_HIST];
static int m_rssi_poz = 0, m_rssi_ile = 0;

inline void m_rssi_dodaj(int rssi) {
  m_rssi_hist[m_rssi_poz] = (int8_t) rssi;
  m_rssi_poz = (m_rssi_poz + 1) % M_HIST;
  if (m_rssi_ile < M_HIST) m_rssi_ile++;
}
inline void m_rssi_zeruj() { m_rssi_ile = 0; m_rssi_poz = 0; }

// Jakość sygnału Wi-Fi: kolor i opis
inline Color m_rssi_kolor(int r) {
  if (r >= -60) return M_ZIELONY;
  if (r >= -70) return M_ZOLTY;
  if (r >= -80) return M_POMARANCZ;
  return M_CZERWONY;
}
inline const char *m_rssi_opis(int r) {
  if (r >= -55) return "bardzo dobry";
  if (r >= -65) return "dobry";
  if (r >= -72) return "wystarczy";
  if (r >= -80) return "słaby";
  return "za słaby";
}
inline int m_rssi_kreski(int r) {
  if (r >= -55) return 4;
  if (r >= -65) return 3;
  if (r >= -75) return 2;
  if (r >= -85) return 1;
  return 0;
}

// Pasek u góry: tytuł ekranu, Wi-Fi, bateria
inline void m_pasek(Display &it, esphome::font::Font *f, const char *tytul, bool wifi, int rssi,
                    int strona, int stron) {
  it.filled_rectangle(0, 0, 240, 20, M_CIEMNY);
  it.printf(4, 2, f, M_SZARY, "%s  %d/%d", tytul, strona, stron);

  // bateria (ikona 22x11) przy prawej krawędzi
  int bx = 212, by = 5;
  it.rectangle(bx, by, 22, 11, Color::WHITE);
  it.filled_rectangle(bx + 22, by + 3, 2, 5, Color::WHITE);
  if (br.usb) {
    // zasilanie z USB: błyskawica
    it.line(bx + 12, by + 1, bx + 8, by + 6, M_ZOLTY);
    it.line(bx + 8, by + 6, bx + 13, by + 5, M_ZOLTY);
    it.line(bx + 13, by + 5, bx + 9, by + 10, M_ZOLTY);
    it.print(bx - 4, 2, f, M_SZARY, TextAlign::TOP_RIGHT, "USB");
  } else if (br.voc > 0) {
    float p = m_bat_procent();
    Color k = p > 40 ? M_ZIELONY : (p > 15 ? M_ZOLTY : M_CZERWONY);
    int w = (int) roundf(18.0f * p / 100.0f);
    if (w > 0) it.filled_rectangle(bx + 2, by + 2, w, 7, k);
    it.printf(bx - 4, 2, f, M_SZARY, TextAlign::TOP_RIGHT, "%.0f%%", p);
  }

  // Wi-Fi: 4 kreski
  int wx = 150, n = wifi ? m_rssi_kreski(rssi) : 0;
  for (int i = 0; i < 4; i++) {
    int h = 3 + i * 3;
    Color k = i < n ? Color::WHITE : M_SZARY;
    if (i < n || wifi) it.filled_rectangle(wx + i * 5, 17 - h, 3, h, i < n ? k : Color(0x45, 0x50, 0x5C));
  }
  if (!wifi) {
    it.line(wx, 4, wx + 17, 16, M_CZERWONY);
    it.line(wx, 16, wx + 17, 4, M_CZERWONY);
  }
}

// Wykres RSSI z ostatnich 2 minut (-95..-35 dBm)
inline void m_wykres_rssi(Display &it, int x, int y, int w, int h) {
  it.rectangle(x, y, w, h, M_CIEMNY);
  for (int d = -50; d >= -90; d -= 10) {
    int yy = y + h - 1 - (int) ((d + 95) * (h - 2) / 60.0f);
    for (int xx = x + 1; xx < x + w - 1; xx += 4) it.draw_pixel_at(xx, yy, M_CIEMNY);
  }
  int start = (m_rssi_poz - m_rssi_ile + M_HIST) % M_HIST;
  int px = -1, py = -1;
  for (int i = 0; i < m_rssi_ile; i++) {
    int r = m_rssi_hist[(start + i) % M_HIST];
    int xx = x + w - 1 - (m_rssi_ile - 1 - i) * (w - 2) / (M_HIST - 1);
    int rr = r < -95 ? -95 : (r > -35 ? -35 : r);
    int yy = y + h - 2 - (int) ((rr + 95) * (h - 3) / 60.0f);
    if (px >= 0) it.line(px, py, xx, yy, m_rssi_kolor(r));
    px = xx; py = yy;
  }
}

// Wykres napięcia baterii: ostatnie 6, 24 albo 48 godzin, także z czasu uśpienia
static int m_zakres = 1;
static const int M_ZAKRESY[3] = {6, 24, 48};
inline void m_wykres_bat(Display &it, esphome::font::Font *f, int x, int y, int w, int h) {
  const int godz = M_ZAKRESY[m_zakres], n = godz * 12;
  const Color siatka(0x50, 0x5C, 0x68);
  it.rectangle(x, y, w, h, M_CIEMNY);
  // skala pionowa dopasowana do danych
  float lo = 9, hi = 0;
  for (int i = 0; i < std::min(n, (int) br.ile); i++) {
    uint16_t s = br.h[(br.poz - 1 - i + 2 * H_ILE) % H_ILE] & 0x1FFF;
    if (!s) continue;
    lo = std::min(lo, s / 1000.0f);
    hi = std::max(hi, s / 1000.0f);
  }
  if (hi == 0) {
    it.print(x + w / 2, y + h / 2, f, M_SZARY, TextAlign::CENTER, "Zbieram pomiary (co 5 min)");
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
    Color k = t == T_USB ? M_ZOLTY : (t == T_SEN ? M_NIEBIESKI : (t == T_EKRAN ? M_ZIELONY : M_POMARANCZ));
    if (px < 0) {
      it.draw_pixel_at(xx, q, k);
    } else {
      it.line(px, py, xx, q, k);
      it.line(px, py + 1, xx, q + 1, k);
    }
    px = xx;
    py = q;
  }
  it.printf(x + 3, y + 1, f, M_SZARY, "%.1f V", hi);
  it.printf(x + 3, y + h - 17, f, M_SZARY, "%.1f V", lo);
  it.printf(x + w - 3, y + 1, f, M_SZARY, TextAlign::TOP_RIGHT, "%d h", godz);
}

// Słupki nauki: ile mAh jest w każdym odcinku napięcia (zielone = zmierzone)
inline void m_wykres_nauki(Display &it, esphome::font::Font *f, int x, int y, int w, int h) {
  float naj = 1, s = m_skala();
  auto ile = [&](int i) { return br.n.razy[i] ? br.n.mah[i] : m_odc_domyslny(i) * s; };
  for (int i = 0; i < B_ODC; i++) naj = std::max(naj, ile(i));
  int sz = w / B_ODC;
  for (int i = 0; i < B_ODC; i++) {
    int sl = std::max(1, (int) (ile(i) / naj * (h - 18)));
    Color k = br.n.razy[i] ? M_ZIELONY : Color(0x45, 0x50, 0x5C);
    if (!br.usb && br.odc == i) k = M_ZOLTY;  // ten odcinek mierzymy teraz
    it.filled_rectangle(x + i * sz, y + h - 17 - sl, sz - 2, sl, k);
  }
  it.print(x, y + h - 16, f, M_SZARY, "3.3 V");
  it.print(x + w / 2, y + h - 16, f, M_SZARY, TextAlign::TOP_CENTER, "napięcie");
  it.print(x + w - 1, y + h - 16, f, M_SZARY, TextAlign::TOP_RIGHT, "4.2 V");
}

// --- sieci Wi-Fi w pobliżu ---
struct MSiec {
  char ssid[33];
  int8_t rssi;
  uint8_t kanal;
  bool znana;
};
static MSiec m_sieci[6];
static int m_sieci_ile = 0;
static uint32_t m_skan_start = 0;

// gdy jest połączenie, sami prosimy o skan; bez połączenia ESPHome skanuje stale
inline void m_sieci_skan(bool wifi) {
  if (!wifi || (m_skan_start && esphome::millis() - m_skan_start < 12000)) return;
  wifi_scan_config_t c = {};
  c.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  c.scan_time.active.min = 60;
  c.scan_time.active.max = 120;
  if (esp_wifi_scan_start(&c, false) == ESP_OK) m_skan_start = esphome::millis() | 1;
}
template<typename W> inline void m_sieci_zbierz(const W &wyniki) {
  if (wyniki.empty()) return;
  MSiec n[6];
  int ile = 0;
  for (const auto &r : wyniki) {
    bool auth = false;
    if (!esphome::wifi::should_show_scan_entry(wyniki, r, auth)) continue;
    MSiec s = {};
    strncpy(s.ssid, r.get_ssid().c_str(), 32);
    s.rssi = r.get_rssi();
    s.kanal = r.get_channel();
    s.znana = r.get_matches();
    int p = ile;
    while (p > 0 && n[p - 1].rssi < s.rssi) {
      if (p < 6) n[p] = n[p - 1];
      p--;
    }
    if (p < 6) {
      n[p] = s;
      if (ile < 6) ile++;
    }
  }
  std::copy(n, n + ile, m_sieci);
  m_sieci_ile = ile;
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
