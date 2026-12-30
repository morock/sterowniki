#pragma once
// =====================================================================
//  Do 8 czujników DHT22 na nogach MCP23017 (v0.95). Sama logika, bez sprzętu (test: narzedzia/test_dht8.cpp).
//  Sprzęt: dht8_i2c.h, ekrany: dht8_ekran.h. Listę czujników trzyma WyjLista (wy_lista.h).
//  Odczyt: cały port układu próbkowany co ok. 18 us, więc 8 czujników mówi naraz. Bit rozpoznajemy po długości stanu 1:
//  ok. 26 us = 0, ok. 70 us = 1. Czas każdej próbki jest zapisany, więc nierówny odczyt nie przesuwa bitów.
// =====================================================================
#include <cmath>
#include "wy_lista.h"

namespace kolaj {

enum DhtWynik : uint8_t { DW_OK, DW_CISZA, DW_BLAD };  // cisza = nikt nie odpowiada, blad = coś słychać, ale się nie zgadza
static const int DHT_PROBEK = 340;

// jeden port MCP23017 (s: 0 = A, 1 = B), m8 = nogi z czujnikami; wynik: ile próbek, 0 = układ nie nadąża za szybkim odczytem, -1 = nie odpowiada.
// start_us: DHT22 wystarczy 1-2 ms, DHT11 potrzebuje co najmniej 18 ms.
// Zostawia układ z BANK = 1: potem trzeba wpisać 0 do 0x05 (robi to dht8_i2c.h, także po restarcie).
template<class M> int dht_port(M &m, uint8_t adres, int s, uint8_t m8, uint8_t *b, uint8_t *dt, uint32_t start_us = 1700) {
  const uint8_t baza = s ? 0x10 : 0;
  const uint16_t k = s ? m8 : m8 << 8;  // A w starszym bajcie
  uint16_t kier, v;
  if (!m.czytaj(adres, 0x00, kier)) return -1;
  if (!m.czytaj(adres, 0x0C, v) || ((v & k) != k && !m.pisz(adres, 0x0C, v | k))) return -1;  // podciąganie
  if (!m.czytaj(adres, 0x14, v) || ((v & k) && !m.pisz(adres, 0x14, v & ~k))) return -1;
  const uint8_t wejscia = (s ? kier & 0xFF : kier >> 8) | m8;
  if (!m.pisz1(adres, 0x0A, 0xA0)) return -1;  // BANK = 1, SEQOP = 1
  int n = 0;
  if (m.pisz1(adres, baza, wejscia & ~m8)) {
    m.czekaj_us(start_us);
    n = m.strumien(adres, baza, wejscia, baza | 0x09, b, dt, DHT_PROBEK, 5700);
  }
  if (!n) m.pisz1(adres, baza, wejscia);
  return n;
}

// b = kolejne stany portu, dt = ile us po poprzedniej próbce, noga = 0-7
inline DhtWynik dht_rozbierz(const uint8_t *b, const uint8_t *dt, int ile, int noga, float &t, float &h, bool *dht11 = nullptr, int *stanow = nullptr) {
  uint8_t dl[48] = {};  // długości kolejnych stanów 1
  int n = 0, tr = -1;   // tr = -1: czekamy na pierwszy stan 0 (odpowiedź czujnika)
  bool byl = false;
  int suma = 0;
  for (int i = 1; i < ile; i++) suma += dt[i];
  if (suma > 23 * (ile - 1)) return DW_BLAD;  // za rzadko: krótki stan 1 wyglądałby jak długi
  for (int i = 0; i < ile; i++) {
    const bool v = b[i] >> noga & 1;
    if (!v) byl = true;
    if (tr >= 0) tr += dt[i];
    if (v && tr < 0 && byl) tr = 0;
    else if (!v && tr >= 0) {
      if (n == 48) return DW_BLAD;
      dl[n++] = tr > 255 ? 255 : tr;
      tr = -1;
    }
  }
  if (stanow) *stanow = n;
  if (!byl || !n) return DW_CISZA;  // linia cały czas w górze albo zwarta do masy
  if (n != 41) return DW_BLAD;      // odpowiedź (80 us) i 40 bitów
  uint8_t d[5] = {};
  for (int i = 0; i < 40; i++) d[i / 8] = d[i / 8] << 1 | (dl[i + 1] > 48);
  if ((uint8_t) (d[0] + d[1] + d[2] + d[3]) != d[4] || !(d[0] | d[1] | d[2] | d[3])) return DW_BLAD;
  if (dht11) *dht11 = d[0] > 3;
  if (d[0] > 3) {  // DHT22 ma tu najwyżej 3 (100,0 %), DHT11 podaje całe procenty i stopnie
    if (d[0] > 95 || d[1] > 9 || d[2] > 60 || (d[3] & 0x7F) > 9) return DW_BLAD;
    h = d[0] + d[1] / 10.0f, t = d[2] + (d[3] & 0x7F) / 10.0f;
    if (d[3] & 0x80) t = -t;
    return DW_OK;
  }
  const float w = (d[0] << 8 | d[1]) / 10.0f, x = ((d[2] & 0x7F) << 8 | d[3]) / 10.0f;
  if (w > 100 || x > 85) return DW_BLAD;
  h = w, t = d[2] & 0x80 ? -x : x;
  return DW_OK;
}

}  // namespace kolaj
