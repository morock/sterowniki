// =====================================================================
//  Nasłuch CAN (v0.89): kolejka ramek, tabela numerów i wiersze zapisu. Sama logika, bez sprzętu.
//  Test: narzedzia/test_can.cpp. Używa tego can_sluch.h.
// =====================================================================
#pragma once
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace kolaj {

static const uint32_t CAN_EXT = 0x80000000u, CAN_RTR = 0x40000000u;  // w polu id
struct CanRamka {
  uint32_t us, id;
  uint8_t dl, d[8];
};
// jeden pisze (przerwanie), jeden czyta (pętla główna); ile = potęga dwójki
struct CanKolejka {
  CanRamka *w = nullptr;
  uint32_t ile = 0;
  std::atomic<uint32_t> pisz{0}, czyt{0}, zgubione{0};
  void wloz(const CanRamka &r) {
    const uint32_t p = pisz.load(std::memory_order_relaxed);
    if (p - czyt.load(std::memory_order_acquire) >= ile) {
      zgubione.store(zgubione.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
      return;
    }
    w[p & (ile - 1)] = r;
    pisz.store(p + 1, std::memory_order_release);
  }
  bool wez(CanRamka &r) {
    const uint32_t c = czyt.load(std::memory_order_relaxed);
    if (c == pisz.load(std::memory_order_acquire)) return false;
    r = w[c & (ile - 1)];
    czyt.store(c + 1, std::memory_order_release);
    return true;
  }
};
struct CanWpis {
  uint32_t id = 0, n = 0, bylo = 0;  // n = ile ramek, bylo = n przy ostatnim liczeniu częstości
  uint16_t hz = 0;
  uint8_t dl = 0, d[8] = {}, zm[8] = {};  // zm = ile sekund temu zmienił się bajt (255 = nigdy)
};
struct CanTabela {
  static const int ILE = 64;
  CanWpis w[ILE];
  int n = 0;
  uint32_t razem = 0;
  bool pelna = false;
  void czysc() { n = 0, razem = 0, pelna = false; }
  // true = nowy numer albo inna treść niż poprzednio
  bool dodaj(const CanRamka &r) {
    razem++;
    int i = 0;
    while (i < n && w[i].id < r.id) i++;  // po kolei numerów
    if (i == n || w[i].id != r.id) {
      if (n == ILE) return pelna = true;
      for (int k = n++; k > i; k--) w[k] = w[k - 1];
      w[i] = CanWpis{};
      w[i].id = r.id, w[i].dl = r.dl, w[i].n = 1;
      memcpy(w[i].d, r.d, 8), memset(w[i].zm, 255, 8);
      return true;
    }
    CanWpis &x = w[i];
    x.n++;
    bool inne = x.dl != r.dl;
    x.dl = r.dl;
    for (int k = 0; k < r.dl; k++)
      if (x.d[k] != r.d[k]) x.d[k] = r.d[k], x.zm[k] = 0, inne = true;
    return inne;
  }
  void sekunda() {
    for (int i = 0; i < n; i++) {
      w[i].hz = w[i].n - w[i].bylo, w[i].bylo = w[i].n;
      for (uint8_t &z : w[i].zm)
        if (z < 254) z++;
    }
  }
};
inline std::string can_nr(uint32_t id) {
  char b[12];
  snprintf(b, sizeof(b), id & CAN_EXT ? "%08X" : "%03X", (unsigned) (id & 0x1FFFFFFF));
  return b;
}
// wiersz jak z programu candump: czytają go SavvyCAN i can-utils
inline int can_wiersz(char *b, size_t r, uint64_t us, const CanRamka &x) {
  int n = snprintf(b, r, "(%010lu.%06lu) can0 %s#", (unsigned long) (us / 1000000), (unsigned long) (us % 1000000), can_nr(x.id).c_str());
  if (x.id & CAN_RTR) n += snprintf(b + n, r - n, "R");
  else
    for (int i = 0; i < x.dl; i++) n += snprintf(b + n, r - n, "%02X", x.d[i]);
  return n + snprintf(b + n, r - n, "\n");
}

}  // namespace kolaj
