// Bociek – Miernik: podgląd modułów w domowej sieci (tylko słucha).
// Moduły 2,8" co 5 s ogłaszają nazwę, rolę i krótki opis stanu (UDP broadcast, port 45028,
// esphome-kociol28/synchro.h). Miernik nic nie wysyła i niczym nie steruje.
// Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
#pragma once
#include <cstring>
#include "lwip/sockets.h"
#include "esphome/core/hal.h"

struct DomModul {
  uint32_t ost;
  uint8_t alarm;
  char nazwa[25];
  char opis[43];
};
static const int DOM_ILE = 12;
static DomModul dom_m[DOM_ILE];
static int dom_gniazdo = -1;

inline bool dom_jest(const DomModul &m) { return m.ost && esphome::millis() - m.ost < 60000; }
inline int dom_obecne() {
  int n = 0;
  for (auto &m : dom_m) n += dom_jest(m);
  return n;
}

inline void dom_sluchaj(bool wifi) {
  if (!wifi) {
    if (dom_gniazdo >= 0) lwip_close(dom_gniazdo);
    dom_gniazdo = -1;
    return;
  }
  if (dom_gniazdo < 0) {
    dom_gniazdo = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (dom_gniazdo < 0) return;
    int jeden = 1;
    lwip_setsockopt(dom_gniazdo, SOL_SOCKET, SO_REUSEADDR, &jeden, sizeof(jeden));
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(45028);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (lwip_bind(dom_gniazdo, (sockaddr *) &a, sizeof(a)) < 0) {
      lwip_close(dom_gniazdo);
      dom_gniazdo = -1;
      return;
    }
  }
  uint8_t b[128];
  for (int k = 0; k < 16; k++) {
    int n = lwip_recv(dom_gniazdo, b, sizeof(b), MSG_DONTWAIT);
    if (n < 0) break;
    // nagłówek: "KOC2", wersja, typ (21 = ogłoszenie), długość, nazwa[24]; dalej rola, alarm, opis[42]
    uint32_t magic;
    memcpy(&magic, b, 4);
    if (n != 32 + 44 || magic != 0x4B4F4332 || b[5] != 21) continue;
    char nazwa[25] = {};
    memcpy(nazwa, b + 8, 24);
    if (!nazwa[0]) continue;
    DomModul *cel = nullptr;
    for (auto &m : dom_m)
      if (m.ost && !strcmp(m.nazwa, nazwa)) cel = &m;
    for (auto &m : dom_m)
      if (!cel && !dom_jest(m)) cel = &m;
    if (!cel) continue;
    memcpy(cel->nazwa, nazwa, sizeof(nazwa));
    cel->alarm = b[33];
    memcpy(cel->opis, b + 34, 42);
    cel->opis[42] = 0;
    cel->ost = esphome::millis() | 1;
  }
}
