#pragma once
// =====================================================================
//  Wyjścia na ekspanderze I2C (v0.94): przekaźniki włączane z ekranu albo z Home Assistanta.
//  Sama logika i rozmowa z układem, bez sprzętu (test: narzedzia/test_wyjscia.cpp). Układ: wy_i2c.h, ekrany: wy_ekran.h.
//  Zasady: po starcie wszystko wyłączone; nogi nie ruszamy, dopóki użytkownik nie powie, jakim stanem się włącza;
//  gdy ekspander straci zasilanie albo zamilknie, wyjścia zostają wyłączone i trzeba je włączyć ponownie.
//  Zapis w NVS (kolaj_urz / wyjscia): stanu wyjść nie zapisujemy.
// =====================================================================
#include "we_lista.h"

namespace kolaj {

enum FlagaWy : uint8_t { YF_JEDEN = 1, YF_GOTOWE = 2, YF_DHT11 = 4 };  // YF_DHT11: dht8_i2c.h  // włącza je 1 (inaczej 0); użytkownik wybrał stan włączający
static const int WY_CZASOW = 6;
static const uint32_t WY_CZAS[WY_CZASOW] = {0, 1, 10, 60, 600, 3600};  // samo gaśnie po tylu sekundach, 0 = nie

// ekspander: MCP23017 ma nogi A w starszym bajcie
inline uint16_t wy_odwroc(uint16_t v) { return v >> 8 | v << 8; }
// maska = nasze nogi, wart = ich poziomy. Pozostałe nogi: PCF zostaje przy 1 (wejście), w MCP ich nie dotykamy.
template<class M> bool wy_pisz(M &m, const WejLista::Uklad &u, uint16_t maska, uint16_t wart) {
  if (u.rodzaj == UW_MCP) {
    const uint16_t k = wy_odwroc(maska), w = wy_odwroc(wart);
    uint16_t v;
    // najpierw poziom, potem kierunek, żeby noga nie mignęła
    if (!m.czytaj(u.adres, 0x14, v) || !m.pisz(u.adres, 0x14, (v & ~k) | (w & k))) return false;
    if (!m.czytaj(u.adres, 0x00, v)) return false;
    return !(v & k) || m.pisz(u.adres, 0x00, v & ~k);
  }
  const uint16_t v = (uint16_t) ~maska | wart;
  const uint8_t b[2] = {(uint8_t) v, (uint8_t) (v >> 8)};
  return m.ciag(u.adres, b, u.rodzaj == UW_PCF8575 ? 2 : 1);
}
// 1 = nogi są takie, jak ustawiliśmy, 0 = układ zaczął od nowa (stracił zasilanie), -1 = nie odpowiada
template<class M> int wy_sprawdz(M &m, const WejLista::Uklad &u, uint16_t maska, uint16_t wart) {
  if (u.rodzaj == UW_MCP) {
    const uint16_t k = wy_odwroc(maska);
    uint16_t kier, v;
    if (!m.czytaj(u.adres, 0x00, kier) || !m.czytaj(u.adres, 0x14, v)) return -1;
    return !(kier & k) && !((v ^ wy_odwroc(wart)) & k);
  }
  uint8_t b[2] = {};
  if (!m.odbierz(u.adres, b, u.rodzaj == UW_PCF8575 ? 2 : 1)) return -1;
  return !((b[0] | b[1] << 8) & maska & ~wart);  // noga trzymana w 0 pokazuje 1
}

class WyjLista {
 public:
  static const int ILE = 8, UKLADOW = 3;
  struct Wy {
    uint8_t uk, noga, flagi, czas;  // uk: 0 = wolne miejsce, inaczej numer układu + 1; czas: numer w WY_CZAS
    char nazwa[12];
  };
  struct Zapis {
    uint8_t wersja = 1, zapas[3] = {};
    WejLista::Uklad uk[UKLADOW] = {};
    Wy w[ILE] = {};
  } z;
  bool wl[ILE] = {};
  uint32_t od[ILE] = {};
  const char *(*tl)(const char *) = [](const char *t) { return t; };

  bool jest(int i) const { return i >= 0 && i < ILE && z.w[i].uk; }
  bool gotowe(int i) const { return jest(i) && (z.w[i].flagi & YF_GOTOWE); }
  int uklad(int sda, int scl, uint8_t adres) const {
    for (int k = 0; k < UKLADOW; k++)
      if (z.uk[k].rodzaj && z.uk[k].sda == sda && z.uk[k].scl == scl && z.uk[k].adres == adres) return k;
    return -1;
  }
  int znajdz(int k, int noga) const {
    for (int i = 0; i < ILE; i++)
      if (k >= 0 && z.w[i].uk == k + 1 && z.w[i].noga == noga) return i;
    return -1;
  }
  int ile() const {
    int n = 0;
    for (const Wy &x : z.w) n += x.uk > 0;
    return n;
  }
  uint16_t maska(int k) const {
    uint16_t m = 0;
    for (int i = 0; i < ILE; i++)
      if (gotowe(i) && z.w[i].uk == k + 1) m |= 1 << z.w[i].noga;
    return m;
  }
  uint16_t wart(int k) const {
    uint16_t m = 0;
    for (int i = 0; i < ILE; i++)
      if (gotowe(i) && z.w[i].uk == k + 1 && wl[i] == ((z.w[i].flagi & YF_JEDEN) != 0)) m |= 1 << z.w[i].noga;
    return m;
  }
  // -1 = brak miejsca (8 wyjść, 3 układy) albo noga zajęta
  int dodaj(const WejLista::Uklad &u, int noga) {
    if (u.rodzaj == UW_PIN || noga < 0 || noga >= uw_nog(u.rodzaj)) return -1;
    int k = uklad(u.sda, u.scl, u.adres), i = 0;
    if (znajdz(k, noga) >= 0) return -1;
    for (int j = 0; j < UKLADOW && k < 0; j++)
      if (!z.uk[j].rodzaj) k = j;
    while (i < ILE && z.w[i].uk) i++;
    if (k < 0 || i == ILE) return -1;
    z.uk[k] = u;
    z.w[i] = {};
    z.w[i].uk = k + 1, z.w[i].noga = noga;
    wl[i] = false;
    nazwij(i, std::string(tl("Wyjscie")) + " " + std::to_string(i + 1));
    return i;
  }
  void nazwij(int i, const std::string &t) {
    if (t.empty()) return;
    strncpy(z.w[i].nazwa, t.c_str(), sizeof(z.w[i].nazwa) - 1);
    z.w[i].nazwa[sizeof(z.w[i].nazwa) - 1] = 0;
  }
  void usun(int i) {
    if (!jest(i)) return;
    const int k = z.w[i].uk - 1;
    z.w[i] = {};
    wl[i] = false;
    for (const Wy &x : z.w)
      if (x.uk == k + 1) return;
    z.uk[k] = {};
  }
  // który stan włącza przekaźnik; od tej chwili noga jest wyjściem
  void stan_wl(int i, bool jeden) {
    wl[i] = false;
    z.w[i].flagi = YF_GOTOWE | (jeden ? YF_JEDEN : 0);
  }
  bool wszystkie_wyl(int k) {  // k = układ, -1 = każdy; wynik: czy coś było włączone
    bool byly = false;
    for (int i = 0; i < ILE; i++)
      if (k < 0 || z.w[i].uk == k + 1) byly |= wl[i], wl[i] = false;
    return byly;
  }
  // samo wyłączanie po czasie: numer wyjścia albo -1
  int po_czasie(uint32_t ms) const {
    for (int i = 0; i < ILE; i++)
      if (gotowe(i) && wl[i] && z.w[i].czas && ms - od[i] >= WY_CZAS[z.w[i].czas] * 1000) return i;
    return -1;
  }
  bool poprawny() const {
    if (z.wersja != 1) return false;
    for (const Wy &x : z.w)
      if (x.uk > UKLADOW || x.czas >= WY_CZASOW || (x.uk && x.noga >= uw_nog(z.uk[x.uk - 1].rodzaj)) || x.nazwa[sizeof(x.nazwa) - 1]) return false;
    return true;
  }
};

// Ekspandery, za którymi użytkownik potwierdził brak niebezpiecznych urządzeń; bez tego ekran tylko pokazuje, że układ jest
struct ZgodyEks {
  static const int ILE = 8;
  uint8_t w[ILE][3] = {};  // sda, scl, adres
  int znajdz(uint8_t a, uint8_t b, uint8_t x) const {
    for (int i = 0; i < ILE; i++)
      if (x && w[i][0] == a && w[i][1] == b && w[i][2] == x) return i;
    return -1;
  }
  void zmien(uint8_t a, uint8_t b, uint8_t x, bool tak) {
    const int i = znajdz(a, b, x);
    if (tak == (i >= 0)) return;
    if (!tak) {
      w[i][2] = 0;
      return;
    }
    for (int j = 0; j < ILE; j++)
      if (!w[j][2] || j == ILE - 1) {
        w[j][0] = a, w[j][1] = b, w[j][2] = x;
        return;
      }
  }
};

}  // namespace kolaj
