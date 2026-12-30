#pragma once
// Wyjścia na ekspanderze (v0.94): zapis do PCF8574 / PCF8575 / MCP23017 na przewodach czujników. Logika: wy_lista.h.
#ifdef Z_BME
#include "we_i2c.h"
#include "wy_lista.h"

namespace kolaj {

inline WyjLista dht8_l;  // v0.95: czujniki DHT22 na MCP23017 (dht8_i2c.h)

class WyjI2C {
 public:
  WyjLista l;
  ZgodyEks zgody;
  void (*zmiana)(int i) = nullptr;  // stan wyjścia do Home Assistanta

  void wczytaj() {
    l.tl = [](const char *t) -> const char * { return TL(t); };
    size_t r = sizeof(l.z), rz = sizeof(zgody);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "wyjscia", &l.z, &r) != ESP_OK || r != sizeof(l.z) || !l.poprawny()) l.z = {};
    if (nvs_get_blob(h, "zgody", &zgody, &rz) != ESP_OK || rz != sizeof(zgody)) zgody = {};
    nvs_close(h);
  }
  void start() { WejI2C::tez = [](int io) { return na_pinie_(io); }; }
  bool wl() const { return l.ile() > 0; }
  bool dziala(int k) const { return k >= 0 && k < WyjLista::UKLADOW && ok_[k]; }
  void zapisz() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_urz", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "wyjscia", &l.z, sizeof(l.z)) == ESP_OK && nvs_set_blob(h, "zgody", &zgody, sizeof(zgody)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
    wej.piny();
  }
  // włączenie, które się nie udało, nie wraca samo po czasie; wyłączenie ponawiamy do skutku
  bool ustaw(int i, bool wl) {
    if (!l.gotowe(i)) return false;
    const int k = l.z.w[i].uk - 1;
    const bool bylo = l.wl[i];
    if (wl && !ok_[k]) return oddaj_(i), false;
    l.wl[i] = wl, l.od[i] = esphome::millis();
    if (!pisz_(k)) {
      l.wl[i] = false;
      padl_(k);
      return oddaj_(i), !wl;
    }
    if (wl != bylo) koc.log(pogoda::K_INFO, std::string(l.z.w[i].nazwa) + ": " + TL(wl ? "wlaczone" : "wylaczone"));
    return oddaj_(i), true;
  }
  void stan_wl(int i, bool jeden) {
    l.stan_wl(i, jeden);
    const int k = l.z.w[i].uk - 1;
    if (!pisz_(k)) padl_(k);
    else ok_[k] = true;
    zapisz();
    oddaj_(i);
  }
  void usun(int i) {
    if (!l.jest(i)) return;
    ustaw(i, false);
    const auto u = l.z.uk[l.z.w[i].uk - 1];
    const uint16_t noga = 1 << l.z.w[i].noga;
    #ifndef POKAZ_WWW
    if (u.rodzaj == UW_MCP && !zajete_(u)) {  // noga znowu jest wejściem, jak po włączeniu zasilania
      MiekkieI2C m(u.sda, u.scl);
      uint16_t v;
      if (m.czytaj(u.adres, 0x00, v)) m.pisz(u.adres, 0x00, v | wy_odwroc(noga));
    }
    #endif
    l.usun(i);
    zapisz();
    wej.zwolnij();
  }
  void wylacz() {  // przed restartem: ekspander sam trzyma stan, więc przekaźnik zostałby włączony
    for (int k = 0; k < WyjLista::UKLADOW; k++)
      if (l.wszystkie_wyl(k)) pisz_(k);
  }
  void tick(uint32_t ms) {
    if (ms < 3000) return;
    for (int i; (i = l.po_czasie(ms)) >= 0;) ustaw(i, false);
    if (ms - ost_ < 1000) return;
    ost_ = ms;
    for (int k = 0; k < WyjLista::UKLADOW; k++) {
      const auto &u = l.z.uk[k];
      if (!u.rodzaj || !l.maska(k)) continue;
      if (!ok_[k]) {  // start albo powrót po ciszy: wszystko wyłączone
        l.wszystkie_wyl(k);
        if (!pisz_(k)) continue;
        if (zle_[k]) koc.log(pogoda::K_OK, std::string(uw_nazwa(u.rodzaj)) + TL(": znowu odpowiada, wyjscia sa wylaczone"));
        ok_[k] = true, zle_[k] = 0;
        oddaj_uklad_(k);
        continue;
      }
      int s = 1;
      #ifndef POKAZ_WWW
      if (zajete_(u)) s = -1;
      else {
        MiekkieI2C m(u.sda, u.scl);
        s = wy_sprawdz(m, u, l.maska(k), l.wart(k));
      }
      #endif
      if (s == 1) {
        zle_[k] = 0;
        continue;
      }
      if (++zle_[k] < 3) continue;  // jeden zakłócony odczyt to jeszcze nie awaria
      padl_(k);
    }
  }

 private:
  static bool na_pinie_(int io);

 public:
  static bool zajete(const WejLista::Uklad &u) { return zajete_(u); }  // na tych pinach słucha GPS albo licznik

 private:
  static bool zajete_(const WejLista::Uklad &u) {
    for (int p = 0; p < 2; p++) {
      const int io = pogoda::czujniki.io(p);
      if ((u.sda == io || u.scl == io) && pogoda::czujniki.nasluch(p)) return true;
    }
    return false;
  }
  bool pisz_(int k) {
    const auto &u = l.z.uk[k];
    if (!l.maska(k)) return true;
    #ifdef POKAZ_WWW
    return true;
    #else
    if (zajete_(u)) return false;
    MiekkieI2C m(u.sda, u.scl);
    for (int i = 0; i < 3; i++)
      if (wy_pisz(m, u, l.maska(k), l.wart(k)) && wy_sprawdz(m, u, l.maska(k), l.wart(k)) == 1) return true;
    return false;
    #endif
  }
  void padl_(int k) {
    const bool byly = l.wszystkie_wyl(k);
    if (ok_[k] || !zle_[k])
      koc.log(byly ? pogoda::K_ALARM : pogoda::K_UWAGA, std::string(uw_nazwa(l.z.uk[k].rodzaj)) + TL(": brak lacznosci albo zanik zasilania, wylaczam wyjscia"));
    ok_[k] = false, zle_[k] = 1;
    oddaj_uklad_(k);
  }
  void oddaj_(int i) { if (zmiana) zmiana(i); }
  void oddaj_uklad_(int k) {
    for (int i = 0; i < WyjLista::ILE; i++)
      if (l.z.w[i].uk == k + 1) oddaj_(i);
  }
  bool ok_[WyjLista::UKLADOW] = {};
  uint8_t zle_[WyjLista::UKLADOW] = {};
  uint32_t ost_ = 0;
};
inline WyjI2C wyj;
inline bool WyjI2C::na_pinie_(int io) {
  for (const auto &u : wyj.l.z.uk)
    if (u.rodzaj && (u.sda == io || u.scl == io)) return true;
  for (const auto &u : dht8_l.z.uk)
    if (u.rodzaj && (u.sda == io || u.scl == io)) return true;
  return false;
}
// czy użytkownik pozwolił ruszać to, co jest za ekspanderem (używany już przez nas = tak)
inline bool eks_zgoda(uint8_t a, uint8_t b, uint8_t x) {
  return wyj.zgody.znajdz(a, b, x) >= 0 || wej.l.uklad(a, b, x) >= 0 || wyj.l.uklad(a, b, x) >= 0 || dht8_l.uklad(a, b, x) >= 0 || lcd_zn.to(a, b, x);
}

}  // namespace kolaj
#endif
