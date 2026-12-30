#pragma once
// Wejścia z nazwami (v0.93): odczyt ekspandera PCF8574 / PCF8575 / MCP23017 na przewodach czujników I2C. Logika: we_lista.h.
// Do PCF nic nie zapisujemy (po włączeniu wszystkie nogi są wejściami). W MCP23017 ustawiamy tylko nogi wybrane przez
// użytkownika: wejście i rezystor podciągający. Pozostałych nóg program nie dotyka.
// Czujnik ruchu może też siedzieć wprost na IO35 (złącze P3), gdy nie zajmuje go GPS, licznik ani CAN.
#ifdef Z_BME
#include "lcd_i2c.h"
#include "we_lista.h"

namespace kolaj {

class WejI2C {
 public:
  WejLista l;
  void (*zdarzenie)(int i, int stan, bool pierwszy) = nullptr;  // stan -1 = układ nie odpowiada
  static inline bool (*tez)(int io) = nullptr;                  // te same przewody mają wyjścia (wy_i2c.h)
  bool (*io35)() = nullptr;                                     // true = IO35 jest wolne

  void wczytaj() {
    l.tl = [](const char *t) -> const char * { return TL(t); };
    size_t r = sizeof(l.z);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "wejscia", &l.z, &r) != ESP_OK || r != sizeof(l.z) || !l.poprawny()) l.z = {};
    nvs_close(h);
  }
  void start() {
    obok_() = CzujnikBme::obok;
    CzujnikBme::obok = [](int io) { return (obok_() && obok_()(io)) || we_pin(io); };
    piny_();
  }
  bool wl() const { return l.ile() > 0; }
  bool na_pinie(int io) const {
    for (const auto &u : l.z.uk)
      if (u.rodzaj && u.rodzaj != UW_PIN && (u.sda == io || u.scl == io)) return true;
    return tez && tez(io);
  }
  void piny() { piny_(); }  // po dodaniu wyjścia
  bool dziala(int k) const { return k >= 0 && k < WejLista::UKLADOW && ok_[k]; }
  void zapisz() {
    piny_();
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "wejscia", &l.z, sizeof(l.z)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
    for (auto &x : ust_) x = 0;  // MCP: wybrane nogi mogły się zmienić
  }
  void usun(int i) {
    l.usun(i);
    zapisz();
    zwolnij();
  }
  void zwolnij() {  // przewody, na których nic już nie siedzi
    for (int p = 0; p < 2; p++) {
        const int io = pogoda::czujniki.io(p);
        if (zajete_piny_ >> p & 1 && !na_pinie(io) && !pogoda::czujniki.nasluch(p) && !(bateria.miernik() && (bateria.sda == io || bateria.scl == io)) &&
            !bme.na_pinie(io) && !(CzujnikBme::obok && CzujnikBme::obok(io)))
          pogoda::czujniki.oddaj(p);
        if (!na_pinie(io)) zajete_piny_ &= ~(1 << p);
    }
  }
  // stan nóg jako bity (noga 0 = bit 0); nic nie przestawia
  static bool czytaj(MiekkieI2C &m, uint8_t rodzaj, uint8_t adres, uint16_t &v) {
    if (rodzaj == UW_MCP) {  // GPIOA jest starszym bajtem
      uint16_t x;
      if (!m.czytaj(adres, 0x12, x)) return false;
      v = x >> 8 | x << 8;
      return true;
    }
    uint8_t b[2] = {};
    if (!m.odbierz(adres, b, rodzaj == UW_PCF8575 ? 2 : 1)) return false;
    v = b[0] | b[1] << 8;
    return true;
  }
  static UkladWe poznaj(MiekkieI2C &m, uint8_t adres) {
    #ifdef POKAZ_WWW
    return UW_PCF8574;
    #endif
    uint8_t b[UW_ODCZYT];
    for (int i = 0; i < 3; i++) {  // drugi raz, gdy wejście akurat się zmieniło
      if (!m.odbierz(adres, b, UW_ODCZYT)) continue;
      const UkladWe u = uklad_we(b);
      if (u == UW_PCF8575 && (adres == 0x23 || adres >= 0x38)) return UW_BRAK;  // tak samo oddaje BH1750 i czujniki AHT
      if (u) return u;
    }
    return UW_BRAK;
  }
  // co 100 ms; jeden odczyt PCF trwa ok. 0,5 ms
  void tick(uint32_t ms) {
    if (ms < 9000) return;
    for (int k = 0; k < WejLista::UKLADOW; k++) {
      const auto &u = l.z.uk[k];
      if (!u.rodzaj) continue;
      if (!ok_[k] && nast_[k] && (int32_t) (ms - nast_[k]) < 0) continue;
      uint16_t v = 0;
      #ifdef POKAZ_WWW
      v = 0xFFFF;
      #else
      const bool zajete = zajete_(u);
      if (zajete || !(u.rodzaj == UW_PIN ? pin_(v) : ekspander_(k, ms, v))) {
        if (ok_[k] && !zajete && ++zle_[k] < 5) continue;
        if (ok_[k] || !nast_[k]) koc.log(pogoda::K_UWAGA, std::string(uw_nazwa(u.rodzaj)) + (zajete ? TL(": zajete przez inna funkcje, wejscia nie dzialaja") : TL(": nie odpowiada, wejscia nie dzialaja")));
        ok_[k] = false, ust_[k] = 0, nast_[k] = (ms + 5000) | 1;
        for (int i = 0; i < WejLista::ILE; i++)
          if (l.z.w[i].uk == k + 1) {
            l.zeruj(i);
            if (zdarzenie) zdarzenie(i, -1, false);
          }
        continue;
      }
      #endif
      if (!ok_[k] && nast_[k]) koc.log(pogoda::K_OK, std::string(uw_nazwa(u.rodzaj)) + TL(": znowu odpowiada"));
      ok_[k] = true, zle_[k] = 0, nast_[k] = 0;
      for (int i = 0; i < WejLista::ILE; i++) {
        if (l.z.w[i].uk != k + 1) continue;
        bool pierwszy = false;
        const int s = l.krok(i, v >> l.z.w[i].noga & 1, ms, pierwszy);
        if (s >= 0 && zdarzenie) zdarzenie(i, s, pierwszy);
      }
    }
  }
  // wejście "zapala ekran" właśnie działa
  bool swiec() const {
    for (int i = 0; i < WejLista::ILE; i++)
      if (l.jest(i) && l.z.w[i].flagi & WF_EKRAN && l.stan[i] == 1) return true;
    return false;
  }
  std::string opis() const {
    std::string t;
    for (int i = 0; i < WejLista::ILE; i++)
      if (l.jest(i)) t += (t.empty() ? "" : ", ") + std::string(l.z.w[i].nazwa) + ": " + TL(l.stan_txt(i));
    return t.empty() ? std::string(TL("brak")) : t;
  }

 private:
  bool ekspander_(int k, uint32_t ms, uint16_t &v) {
    const auto &u = l.z.uk[k];
    MiekkieI2C m(u.sda, u.scl);
    // MCP po zaniku zasilania zapomina ustawienia, więc co 10 s je sprawdzamy
    if (u.rodzaj == UW_MCP && !(ust_[k] && ms - ust_[k] < 10000) && !mcp_(m, k, ms)) return false;
    return czytaj(m, u.rodzaj, u.adres, v);
  }
  bool mcp_(MiekkieI2C &m, int k, uint32_t ms) {
    const uint16_t n = l.nogi(k), maska = n >> 8 | n << 8;
    uint16_t v;
    for (uint8_t rej : {0x00, 0x0C}) {  // IODIR (1 = wejście), GPPU (1 = podciąganie)
      if (!m.czytaj(l.z.uk[k].adres, rej, v)) return false;
      if ((v & maska) != maska && !m.pisz(l.z.uk[k].adres, rej, v | maska)) return false;
    }
    ust_[k] = ms | 1;
    return true;
  }
  static bool we_pin(int io);
  static bool (*&obok_())(int) {
    static bool (*f)(int) = nullptr;
    return f;
  }
  static bool pin_(uint16_t &v) {
    gpio_set_direction(GPIO_NUM_35, GPIO_MODE_INPUT);
    v = gpio_get_level(GPIO_NUM_35);
    return true;
  }
  bool zajete_(const WejLista::Uklad &u) const {  // na pinie słucha GPS, licznik albo CAN
    if (u.rodzaj == UW_PIN) return io35 && !io35();
    for (int p = 0; p < 2; p++) {
      const int io = pogoda::czujniki.io(p);
      if ((u.sda == io || u.scl == io) && pogoda::czujniki.nasluch(p)) return true;
    }
    return false;
  }
  void piny_() {
    for (int p = 0; p < 2; p++) {
      if (na_pinie(pogoda::czujniki.io(p))) zajete_piny_ |= 1 << p;
      if (na_pinie(pogoda::czujniki.io(p)) && !pogoda::czujniki.zajety(p) && !pogoda::czujniki.nasluch(p)) pogoda::czujniki.zajmij(p);
    }
  }
  uint8_t zajete_piny_ = 0;
  bool ok_[WejLista::UKLADOW] = {};
  uint8_t zle_[WejLista::UKLADOW] = {};
  uint32_t nast_[WejLista::UKLADOW] = {}, ust_[WejLista::UKLADOW] = {};
};
inline WejI2C wej;
inline bool WejI2C::we_pin(int io) { return wej.na_pinie(io); }

}  // namespace kolaj
#endif
