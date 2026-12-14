// Bociek – Miernik Wi-Fi (LilyGO T-Display): rysowanie i pomocnicze funkcje.
// Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
#pragma once
#include <cmath>
#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"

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

// Zasilanie z USB. Płytka nie ma osobnego sygnału USB, więc patrzymy na skok
// napięcia akumulatora: po podłączeniu ładowarki rośnie o ok. 0,06–0,12 V
// w kilka sekund, po odłączeniu tak samo spada. Rozładowanie jest powolne.
static bool m_usb = false;
static float m_usb_hist[10];
static int m_usb_poz = 0, m_usb_ile = 0;

inline void m_usb_probka(float v) {
  if (std::isnan(v)) return;
  if (m_usb_ile == 3) m_usb = v > 4.27f;  // pierwsza ocena po starcie
  if (v > 4.45f) m_usb = true;            // USB bez akumulatora
  if (m_usb_ile >= 8) {
    float d = v - m_usb_hist[(m_usb_poz + 10 - 8) % 10];  // zmiana w 8 s
    if (d > 0.045f) m_usb = true;
    else if (d < -0.045f && v < 4.45f) m_usb = false;
  }
  m_usb_hist[m_usb_poz] = v;
  m_usb_poz = (m_usb_poz + 1) % 10;
  if (m_usb_ile < 10) m_usb_ile++;
}

// Historia (próbki co 1 s dla Wi-Fi, co 1 min dla baterii)
static const int M_HIST = 120;
static int8_t m_rssi_hist[M_HIST];
static int m_rssi_poz = 0, m_rssi_ile = 0;
static uint16_t m_bat_hist[M_HIST];  // mV
static int m_bat_poz = 0, m_bat_ile = 0;

inline void m_rssi_dodaj(int rssi) {
  m_rssi_hist[m_rssi_poz] = (int8_t) rssi;
  m_rssi_poz = (m_rssi_poz + 1) % M_HIST;
  if (m_rssi_ile < M_HIST) m_rssi_ile++;
}
inline void m_rssi_zeruj() { m_rssi_ile = 0; m_rssi_poz = 0; }

inline void m_bat_dodaj(float v) {
  if (std::isnan(v)) return;
  m_bat_hist[m_bat_poz] = (uint16_t) (v * 1000.0f);
  m_bat_poz = (m_bat_poz + 1) % M_HIST;
  if (m_bat_ile < M_HIST) m_bat_ile++;
}

// Procent naładowania ogniwa Li-Ion/Li-Po z napięcia (krzywa rozładowania)
inline float m_bat_procent(float v) {
  if (std::isnan(v)) return NAN;
  static const float V[] = {3.30f, 3.50f, 3.60f, 3.65f, 3.70f, 3.75f, 3.80f, 3.90f, 4.00f, 4.10f, 4.20f};
  static const float P[] = {0, 5, 12, 20, 30, 40, 50, 65, 80, 90, 100};
  if (v <= V[0]) return 0;
  if (v >= V[10]) return 100;
  for (int i = 1; i < 11; i++)
    if (v < V[i]) return P[i - 1] + (P[i] - P[i - 1]) * (v - V[i - 1]) / (V[i] - V[i - 1]);
  return 100;
}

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
                    float v, int strona, int stron) {
  it.filled_rectangle(0, 0, 240, 20, M_CIEMNY);
  it.printf(4, 2, f, M_SZARY, "%s  %d/%d", tytul, strona, stron);

  // bateria (ikona 22x11) przy prawej krawędzi
  int bx = 212, by = 5;
  it.rectangle(bx, by, 22, 11, Color::WHITE);
  it.filled_rectangle(bx + 22, by + 3, 2, 5, Color::WHITE);
  if (m_usb) {
    // zasilanie z USB: błyskawica
    it.line(bx + 12, by + 1, bx + 8, by + 6, M_ZOLTY);
    it.line(bx + 8, by + 6, bx + 13, by + 5, M_ZOLTY);
    it.line(bx + 13, by + 5, bx + 9, by + 10, M_ZOLTY);
    it.print(bx - 4, 2, f, M_SZARY, TextAlign::TOP_RIGHT, "USB");
  } else if (!std::isnan(v)) {
    float p = m_bat_procent(v);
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

// Wykres napięcia baterii z ostatnich 2 godzin (3,3..4,3 V)
inline void m_wykres_bat(Display &it, int x, int y, int w, int h) {
  it.rectangle(x, y, w, h, M_CIEMNY);
  int start = (m_bat_poz - m_bat_ile + M_HIST) % M_HIST;
  int px = -1, py = -1;
  for (int i = 0; i < m_bat_ile; i++) {
    float v = m_bat_hist[(start + i) % M_HIST] / 1000.0f;
    if (v < 3.3f) v = 3.3f;
    if (v > 4.3f) v = 4.3f;
    int xx = x + w - 1 - (m_bat_ile - 1 - i) * (w - 2) / (M_HIST - 1);
    int yy = y + h - 2 - (int) ((v - 3.3f) * (h - 3));
    if (px >= 0) it.line(px, py, xx, yy, M_ZIELONY);
    px = xx; py = yy;
  }
}
