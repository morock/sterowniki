#pragma once
// Ekrany DHT22 na MCP23017 (v0.95): lista z odczytami i szukanie, jeden czujnik. Sprzęt: dht8_i2c.h.
#ifdef Z_BME
#include "dht8_i2c.h"

namespace kolaj {

inline int dht8_e = 0;
inline std::string dht8_txt(int i) {
  return std::isnan(dht8.t[i]) ? std::string(TL("brak odczytu")) : esphome::str_sprintf("%.1f C   %.0f %%", dht8.t[i], dht8.h[i]);
}
inline void buduj_dht8(lv_obj_t *l) {
  lv_obj_t *r = nullptr;
  for (int i = 0, n = 0; i < Dht8::ILE; i++) {
    if (!dht8.l.jest(i)) continue;
    if (n++ % 2 == 0) r = u_rzad(l, 42);
    u_kafel_opis(r, 149, 42, dht8.l.z.w[i].nazwa, dht8_txt(i), A_DHT8_I0 + i, false);
  }
  if (!dht8.wl()) u_opis(l, "Nic tu jeszcze nie ma.");
  if (dht8.szukam) u_opis(l, "Szukam, ok. 8 sekund...", 0xFFD166);
  else if (dht8.znalazl >= 0) u_opis(l, esphome::str_sprintf("Nowych czujnikow: %d", dht8.znalazl).c_str(), dht8.znalazl ? 0x81C995 : 0xFFD166);
  if (!dht8.szukam && dht8.znalazl >= 0 && !dht8.raport.empty()) u_opis(l, dht8.raport.c_str(), 0xC8D0D8);
  if (dht8.u.rodzaj == UW_MCP) {
    if (!dht8.szukam) u_przycisk_szer(l, "Szukaj czujnikow (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_DHT8_SZUKAJ, 0x2E7D32, &lv_font_montserrat_12);
    u_opis(l, "Szukanie na chwile daje 0 na wolne nogi tego ekspandera. Odlacz od nich wszystko, co nie jest czujnikiem.", 0xFFD166);
  } else {
    u_przycisk_szer(l, "Dodaj z ekspandera", LV_EVENT_CLICKED, A_URZ, 0, &lv_font_montserrat_12);
    u_opis(l, "Dotknij MCP23017 na liscie, potem: Czujniki DHT22.");
  }
  u_opis(l, "Do 8 czujnikow DHT22 na nogach A0 - A6 i B0 - B6 ekspandera MCP23017: plus do 3.3V, minus do GND, DATA do nogi. Goly czujnik: rezystor 4,7 - 10 k miedzy DATA i 3.3V.");
  u_opis(l, "W Home Assistancie nowe czujniki pojawia sie po restarcie modulu.");
}
inline void buduj_dht81(lv_obj_t *l) {
  const int i = dht8_e;
  if (!dht8.l.jest(i)) return;
  const auto &w = dht8.l.z.w[i];
  const auto &u = dht8.l.z.uk[w.uk - 1];
  lv_obj_t *k = u_karta(l, w.nazwa, 0x8FD3FF);
  u_napis(k, dht8_txt(i).c_str(), &lv_font_montserrat_16, 0xFFFFFF);
  u_opis(k, esphome::str_sprintf("%s, %s 0x%02X. Home Assistant: DHT %d", noga_txt(u.rodzaj, w.noga).c_str(), uw_nazwa(u.rodzaj), (unsigned) u.adres, i + 1).c_str());
  u_opis(l, esphome::str_sprintf("Odczyty dobre: %u, zle: %u. Probka co %u us.", (unsigned) dht8.dobre[i], (unsigned) dht8.zle[i], (unsigned) dht8.co_us).c_str(), 0xC8D0D8);
  if (dht8.wynik[i] == DW_CISZA) u_opis(l, "Czujnik milczy: sprawdz zasilanie i przewod DATA.", 0xFFD166);
  if (dht8.wynik[i] == DW_BLAD) u_opis(l, "Zaklocony odczyt: krotszy przewod albo mocniejszy rezystor (4,7 k do 3.3V).", 0xFFD166);
  u_przycisk_szer(l, "Nazwa", LV_EVENT_CLICKED, A_DHT8_NAZWA, 0, &lv_font_montserrat_12);
  u_przycisk_szer(l, "Usun (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_DHT8_USUN, 0xB23A3A, &lv_font_montserrat_12);
}
inline int dht8_akcja(int a) {
  if (a == A_DHT8 || a == A_DHT8_EKS) {
    const Urz &x = urz_e.x;
    dht8.u = {}, dht8.znalazl = -1;
    if (a == A_DHT8_EKS && x.rodzaj == U_INNE && Urzadzenia::jaki(x.x) == UW_MCP && eks_zgoda(x.a, x.b, x.x)) dht8.u = {UW_MCP, x.a, x.b, x.x};
    return E_DHT8;
  }
  if (a == A_DHT8_SZUKAJ) return dht8.szukaj(), (int) E_DHT8;
  if (a >= A_DHT8_I0) return dht8_e = a - A_DHT8_I0, dht8.l.jest(dht8_e) ? (int) E_DHT81 : 0;
  if (!dht8.l.jest(dht8_e)) return 0;
  if (a == A_DHT8_USUN) return dht8.usun(dht8_e), (int) E_DHT8;
  wpis_otworz(W_WEJSCIE, 200 + dht8_e);
  wpis.wroc = E_DHT81;
  wpis.t = dht8.l.z.w[dht8_e].nazwa;
  return E_WPIS;
}

}  // namespace kolaj
#endif
