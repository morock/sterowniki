#pragma once
// =====================================================================
//  Wejścia z nazwami na ekspanderze I2C (v0.93): co jest podłączone do której nogi i kiedy naprawdę zadziałało.
//  Sama logika, bez sprzętu (test: narzedzia/test_wejscia_i2c.cpp). Układ: we_i2c.h, ekrany: we_ekran.h.
//  Zapis w NVS (kolaj_urz / wejscia): numerów rodzajów nie zmieniać, nowe dopisywać na końcu.
// =====================================================================
#include <cstdint>
#include <cstring>
#include <string>

namespace kolaj {

enum UkladWe : uint8_t { UW_BRAK, UW_PCF8574, UW_PCF8575, UW_MCP, UW_PIN };  // PIN = wprost pin ESP32 (sda), bez ekspandera
static const int UW_ODCZYT = 46;
// Rozpoznanie układu samym odczytem: numer rejestru wysłany do PCF8574 przestawiłby jego wyjścia (przekaźniki!).
// PCF8574 oddaje w kółko ten sam bajt, PCF8575 dwa na zmianę, MCP23017 swoje 22 rejestry od miejsca, w którym stoi.
inline UkladWe uklad_we(const uint8_t *b, int n = UW_ODCZYT) {
  auto okres = [&](int k) {
    for (int i = k; i < n; i++)
      if (b[i] != b[i - k]) return false;
    return true;
  };
  return okres(1) ? UW_PCF8574 : okres(2) ? UW_PCF8575 : n > 30 && okres(22) ? UW_MCP : UW_BRAK;
}
inline const char *uw_nazwa(uint8_t u) { return u == UW_PCF8574 ? "PCF8574" : u == UW_PCF8575 ? "PCF8575" : u == UW_MCP ? "MCP23017" : u == UW_PIN ? "IO35" : "?"; }
inline int uw_nog(uint8_t u) { return u == UW_PCF8574 ? 8 : u == UW_PCF8575 || u == UW_MCP ? 16 : u == UW_PIN; }
// MCP23017: A7 i B7 to według producenta tylko wyjścia
inline bool noga_we(uint8_t u, int n) { return n >= 0 && n < uw_nog(u) && !(u == UW_MCP && n % 8 == 7); }
inline std::string noga_txt(uint8_t u, int n) {  // tak, jak na płytce
  const char g = (char) ('0' + n % 8);
  if (u == UW_PIN) return uw_nazwa(u);
  if (u == UW_MCP) return std::string(n < 8 ? "A" : "B") + g;
  if (u == UW_PCF8575) return std::string(n < 8 ? "P0" : "P1") + g;
  return std::string("P") + g;
}

enum RodzajWe : uint8_t { WR_DRZWI, WR_OKNO, WR_ZALANIE, WR_RUCH, WR_PRZYCISK, WR_INNE, WR_ILE };
enum FlagaWe : uint8_t { WF_JEDEN = 1, WF_KOMUNIKAT = 2, WF_EKRAN = 4 };  // działa przy 1 (inaczej przy 0), wiadomość, zapala ekran
struct RodzajWeOpis {
  const char *nazwa, *tak, *nie;
  uint8_t flagi;
  uint16_t ms;  // tyle musi trwać nowy stan
};
static const RodzajWeOpis WE_ROD[WR_ILE] = {
    {"Drzwi", "otwarte", "zamkniete", WF_JEDEN, 300},  {"Okno", "otwarte", "zamkniete", WF_JEDEN, 300},
    {"Zalanie", "WODA!", "sucho", WF_KOMUNIKAT, 2000}, {"Ruch", "jest ruch", "spokoj", WF_JEDEN | WF_EKRAN, 100},
    {"Przycisk", "wcisniety", "puszczony", 0, 0},      {"Inne", "wlaczone", "wylaczone", 0, 300}};

class WejLista {
 public:
  static const int ILE = 8, UKLADOW = 3;
  struct Uklad {
    uint8_t rodzaj, sda, scl, adres;
  };
  struct We {
    uint8_t uk, noga, rodzaj, flagi;  // uk: 0 = wolne miejsce, inaczej numer układu + 1
    char nazwa[12];
  };
  struct Zapis {
    uint8_t wersja = 1, zapas[3] = {};
    Uklad uk[UKLADOW] = {};
    We w[ILE] = {};
  } z;
  int8_t stan[ILE] = {-1, -1, -1, -1, -1, -1, -1, -1};  // -1 = jeszcze nie wiadomo

  const char *(*tl)(const char *) = [](const char *t) { return t; };  // język interfejsu

  bool jest(int i) const { return i >= 0 && i < ILE && z.w[i].uk; }
  int ile() const {
    int n = 0;
    for (const We &x : z.w) n += x.uk > 0;
    return n;
  }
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
  uint16_t nogi(int k) const {
    uint16_t m = 0;
    for (const We &x : z.w)
      if (x.uk == k + 1) m |= 1 << x.noga;
    return m;
  }
  // -1 = brak miejsca (8 wejść, 3 układy) albo noga już zajęta
  int dodaj(const Uklad &u, int noga, uint8_t rodzaj) {
    if (!noga_we(u.rodzaj, noga) || rodzaj >= WR_ILE) return -1;
    int k = uklad(u.sda, u.scl, u.adres);
    if (znajdz(k, noga) >= 0) return -1;
    for (int j = 0; j < UKLADOW && k < 0; j++)
      if (!z.uk[j].rodzaj) k = j;
    int i = 0;
    while (i < ILE && z.w[i].uk) i++;
    if (k < 0 || i == ILE) return -1;
    z.uk[k] = u;
    z.w[i] = {};
    z.w[i].uk = k + 1, z.w[i].noga = noga;
    ustaw_rodzaj(i, rodzaj);
    return i;
  }
  void ustaw_rodzaj(int i, uint8_t rodzaj) {
    We &x = z.w[i];
    std::string stara = x.nazwa;
    bool wlasna = !stara.empty();
    for (const RodzajWeOpis &r : WE_ROD) wlasna &= stara.compare(0, strlen(tl(r.nazwa)), tl(r.nazwa)) != 0;
    x.rodzaj = rodzaj, x.flagi = WE_ROD[rodzaj].flagi;
    zeruj(i);
    if (wlasna) return;
    x.nazwa[0] = 0;
    std::string t = tl(WE_ROD[rodzaj].nazwa);
    for (int n = 2; zajeta_(t); n++) t = std::string(tl(WE_ROD[rodzaj].nazwa)) + " " + std::to_string(n);
    nazwij(i, t);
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
    zeruj(i);
    if (!nogi(k)) z.uk[k] = {};
  }
  void zeruj(int i) { stan[i] = nowy_[i] = -1; }
  // odczyt nogi; wynik: -1 = bez zmian, 0 / 1 = nowy stan. Pierwszy stan po starcie: pierwszy = true.
  int krok(int i, bool poziom, uint32_t ms, bool &pierwszy) {
    const We &x = z.w[i];
    const int v = poziom == ((x.flagi & WF_JEDEN) != 0);
    if (v != nowy_[i]) nowy_[i] = v, od_[i] = ms;
    if (v == stan[i] || ms - od_[i] < WE_ROD[x.rodzaj].ms) return -1;
    pierwszy = stan[i] < 0;
    return stan[i] = v;
  }
  const char *stan_txt(int i) const { return stan[i] < 0 ? "--" : stan[i] ? WE_ROD[z.w[i].rodzaj].tak : WE_ROD[z.w[i].rodzaj].nie; }
  bool poprawny() const {
    if (z.wersja != 1) return false;
    for (const We &x : z.w)
      if (x.uk > UKLADOW || x.rodzaj >= WR_ILE || (x.uk && x.noga >= uw_nog(z.uk[x.uk - 1].rodzaj)) || x.nazwa[sizeof(x.nazwa) - 1]) return false;
    return true;
  }

 private:
  bool zajeta_(const std::string &t) const {
    for (const We &x : z.w)
      if (x.uk && t == x.nazwa) return true;
    return false;
  }
  int8_t nowy_[ILE] = {-1, -1, -1, -1, -1, -1, -1, -1};
  uint32_t od_[ILE] = {};
};

}  // namespace kolaj
