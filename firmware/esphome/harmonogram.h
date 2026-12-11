// =====================================================================
//  KolajTool - harmonogram pracy rekuperatora
//
//  6 przedziałów: godzina startu (minuty od północy) + tryb.
//  Tryby: 0 = Auto (sterownik Renovent), 1..3 = bieg, 4 = OFF, -1 = nieużywany.
//  Obowiązuje przedział z najpóźniejszą godziną startu <= teraz; przed
//  pierwszym przedziałem dnia działa ostatni z poprzedniego dnia.
//  Harmonogram zmienia tryb tylko w chwili przejścia między przedziałami,
//  więc ręczna zmiana obowiązuje do następnej pozycji harmonogramu.
// =====================================================================
#pragma once
#include <array>
#include <string>
#include "esphome/core/helpers.h"

namespace kolaj {

static const int HARM_N = 6;
static const int TRYB_OFF = 4;

inline const char *tryb_txt(int t) {
  static const char *const T[5] = {"Auto", "Bieg 1", "Bieg 2", "Bieg 3", "OFF"};
  if (t < 0) return "-- wyl --";
  return t <= 4 ? T[t] : "?";
}

inline uint32_t tryb_kolor(int t) {
  static const uint32_t K[5] = {0x1E88E5, 0x2E7D32, 0x2E7D32, 0x2E7D32, 0xB23A3A};
  return (t < 0 || t > 4) ? 0x37474F : K[t];
}

inline std::string hhmm(int m) { return esphome::str_sprintf("%02d:%02d", (m / 60) % 24, m % 60); }

// Tryb obowiązujący o minucie `m`; zwraca -1, gdy harmonogram pusty.
inline int harm_teraz(const std::array<int, HARM_N> &g, const std::array<int, HARM_N> &tr, int m, int &od,
                      int &nast, int &nast_tryb) {
  int best = -1, bestg = -1, ost = -1, ostg = -1;
  for (int i = 0; i < HARM_N; i++) {
    if (tr[i] < 0) continue;
    if (g[i] <= m && g[i] > bestg) { best = i; bestg = g[i]; }
    if (g[i] > ostg) { ost = i; ostg = g[i]; }
  }
  if (best < 0) best = ost;
  if (best < 0) return -1;
  od = g[best];
  int n = -1, ng = 100000, pierw = -1, pierwg = 100000;
  for (int i = 0; i < HARM_N; i++) {
    if (tr[i] < 0) continue;
    if (g[i] > m && g[i] < ng) { n = i; ng = g[i]; }
    if (g[i] < pierwg) { pierw = i; pierwg = g[i]; }
  }
  if (n < 0) n = pierw;
  nast = g[n];
  nast_tryb = tr[n];
  return tr[best];
}

// Kolejny tryb po kliknięciu przycisku trybu w wierszu: wył -> OFF -> Auto -> 1 -> 2 -> 3 -> wył
inline int nastepny_tryb(int t) {
  switch (t) {
    case -1: return TRYB_OFF;
    case TRYB_OFF: return 0;
    case 3: return -1;
    default: return t + 1;
  }
}

}  // namespace kolaj
