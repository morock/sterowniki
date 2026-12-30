#pragma once
// Ekrany wejść z nazwami (v0.93): lista, wybór nogi na ekspanderze i ustawienia jednego wejścia. Sprzęt: we_i2c.h.
#ifdef Z_BME
#include "we_i2c.h"
#include "wy_ekran.h"

namespace kolaj {

struct WejEkran {
  int i = 0, skad = E_WEJ;  // otwarte wejście i skąd
  uint8_t rodzaj = UW_BRAK;
  bool wy = false;  // ekran nóg wybiera wyjście, nie wejście
  lv_obj_t *n[16] = {}, *stan = nullptr;
};
inline WejEkran wej_e;
inline int wej_skad() { return wej_e.skad; }
inline uint32_t wej_ruch = 0;  // kiedy ostatnio działało wejście, które zapala ekran

inline void buduj_wej(lv_obj_t *l) {
  lv_obj_t *r = nullptr;
  for (int i = 0, n = 0; i < WejLista::ILE; i++) {
    if (!wej.l.jest(i)) continue;
    if (n++ % 2 == 0) r = u_rzad(l, 42);
    u_kafel_opis(r, 149, 42, wej.l.z.w[i].nazwa, TL(wej.l.stan_txt(i)), A_WEJ_I0 + i, wej.l.stan[i] == 1);
  }
  if (!wej.wl()) u_opis(l, "Nic tu jeszcze nie ma.");
  const bool wolne = !wej.io35 || wej.io35();
  if (wej.l.uklad(35, 0, 0) < 0) {
    if (wolne) u_przycisk_szer(l, "Dodaj czujnik ruchu na IO35", LV_EVENT_CLICKED, A_WEJ_RUCH35, 0x2E7D32, &lv_font_montserrat_12);
    u_opis(l, wolne ? "Zlacze P3: OUT do IO35, minus do GND, a 3,3 V ze zlacza CN1. Najwyzej 3,3 V!" : "IO35 jest zajete. Zwolnij go: wylacz GPS, licznik albo nasluch CAN na tym pinie.", wolne ? 0x8A949E : 0xFFD166);
  } else if (!wolne) {
    u_opis(l, "IO35 jest zajete. Zwolnij go: wylacz GPS, licznik albo nasluch CAN na tym pinie.", 0xFFD166);
  }
  u_przycisk_szer(l, "Dodaj z ekspandera", LV_EVENT_CLICKED, A_URZ, 0, &lv_font_montserrat_12);
  u_opis(l, "Dotknij ekspandera na liscie, potem: Wejscia. W Home Assistancie nowe wejscie pojawi sie po restarcie modulu.");
}

inline void odswiez_wejnogi() {
  if (!wej_e.n[0]) return;
  const Urz &x = urz_e.x;
  uint16_t v = 0xFFF7;
  #ifndef POKAZ_WWW
  MiekkieI2C m(x.a, x.b);
  const bool ok = WejI2C::czytaj(m, wej_e.rodzaj, x.x, v);
  #else
  const bool ok = true;
  #endif
  static uint32_t bylo = 0;  // do logu: stan nóg po każdej zmianie, A0 = najmłodszy bit
  const uint32_t jest = ok ? 0x10000u | v : 1;
  if (jest != bylo) bylo = jest, ESP_LOGI("wejscia", "Nogi 0x%02X: %s%04X", x.x, ok ? "" : "brak odpowiedzi ", v);
  for (int i = 0; i < uw_nog(wej_e.rodzaj); i++)
    if (wej_e.n[i]) u_txt(wej_e.n[i], noga_txt(wej_e.rodzaj, i) + ": " + (!ok ? "-" : v >> i & 1 ? "1" : "0"));
}
inline void buduj_wejnogi(lv_obj_t *l) {
  const Urz &x = urz_e.x;
  const int k = wej.l.uklad(x.a, x.b, x.x), kw = wyj.l.uklad(x.a, x.b, x.x), kd = dht8_l.uklad(x.a, x.b, x.x);
  const bool wy = wej_e.wy;
  if (wy) u_opis(l, "Dotknij nogi, do ktorej idzie sterowanie przekaznika (IN). Samo dodanie niczego nie wlacza.", 0xC8D0D8);
  else u_opis(l, "Styk miedzy noga i GND: zewrzyj go i patrz, ktora noga zmienia sie na 0. Potem jej dotknij.", 0xC8D0D8);
  lv_obj_t *r = nullptr;
  for (int i = 0; i < uw_nog(wej_e.rodzaj); i++) {
    if (i % 4 == 0) r = u_rzad(l, 34);
    const bool we = wej.l.znajdz(k, i) >= 0, uz = wyj.l.znajdz(kw, i) >= 0, dht = dht8_l.znajdz(kd, i) >= 0, moze = !dht && (wy ? !we : noga_we(wej_e.rodzaj, i) && !uz);
    lv_obj_t *b = u_przycisk(r, "", akcja_cb, LV_EVENT_CLICKED, moze ? A_WEJ_N0 + i : (int) A_NIC, !moze ? 0x3A3A3A : we || uz ? 0x1E88E5 : 0);
    lv_obj_set_size(b, 73, 34);
    wej_e.n[i] = lv_obj_get_child(b, 0);
    lv_obj_null_on_delete(&wej_e.n[i]);
  }
  if (wy) {
    u_opis(l, "Wyroznione: juz uzywane. Szare: zajete przez wejscia albo DHT22.");
    return odswiez_wejnogi();
  }
  u_opis(l, "Nie wybieraj nog, do ktorych sa podlaczone przekazniki albo inne wyjscia. Wyroznione: juz uzywane.", 0xFFD166);
  if (wej_e.rodzaj == UW_MCP) u_opis(l, "Szare A7 i B7 moga byc tylko wyjsciami.");
  odswiez_wejnogi();
}

inline void odswiez_wej1() {
  if (!wej_e.stan || !wej.l.jest(wej_e.i)) return;
  u_txt(wej_e.stan, std::string(TL("Teraz: ")) + TL(wej.l.stan_txt(wej_e.i)));
  u_kolor(wej_e.stan, wej.l.stan[wej_e.i] == 1 ? 0xFFD166 : 0xFFFFFF);
}
inline void buduj_wej1(lv_obj_t *l) {
  const int i = wej_e.i;
  if (!wej.l.jest(i)) return;
  const auto &w = wej.l.z.w[i];
  const auto &u = wej.l.z.uk[w.uk - 1];
  lv_obj_t *k = u_karta(l, w.nazwa, 0x8FD3FF);
  wej_e.stan = u_napis(k, "", &lv_font_montserrat_16, 0xFFFFFF);
  lv_obj_null_on_delete(&wej_e.stan);
  if (u.rodzaj == UW_PIN) u_opis(k, "IO35, zlacze P3. Czujnik ruchu po wlaczeniu zasilania rozgrzewa sie ok. minuty.");
  else u_opis(k, esphome::str_sprintf("%s, %s 0x%02X", noga_txt(u.rodzaj, w.noga).c_str(), uw_nazwa(u.rodzaj), (unsigned) u.adres).c_str());
  Przycisk p[WR_ILE];
  for (int r = 0; r < WR_ILE; r++) p[r] = {TL(WE_ROD[r].nazwa), A_WEJ_ROD0 + r, w.rodzaj == r ? 0x1E88E5u : 0u};
  u_menu(l, p, WR_ILE, 32);
  auto para = [&](const char *a, int aa, const char *b, int ab) {
    lv_obj_t *r = u_rzad(l, 32);
    lv_obj_set_size(u_przycisk(r, a, akcja_cb, LV_EVENT_CLICKED, aa, 0, &lv_font_montserrat_12), 149, 32);
    lv_obj_set_size(u_przycisk(r, b, akcja_cb, LV_EVENT_CLICKED, ab, 0, &lv_font_montserrat_12), 149, 32);
  };
  para("Nazwa", A_WEJ_NAZWA, "Odwroc dzialanie", A_WEJ_ODWR);
  para(w.flagi & WF_KOMUNIKAT ? "Komunikat: tak" : "Komunikat: nie", A_WEJ_KOM, w.flagi & WF_EKRAN ? "Zapala ekran: tak" : "Zapala ekran: nie", A_WEJ_EKR);
  u_przycisk_szer(l, "Usun (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_WEJ_USUN, 0xB23A3A, &lv_font_montserrat_12);
  odswiez_wej1();
}

// wynik: ekran do otwarcia, 0 = żaden
inline int wej_akcja(int a) {
  if (a == A_WEJ_NOGI || a == A_WYJ_NOGI) {
    const Urz &x = urz_e.x;
    if (x.rodzaj != U_INNE || !pcf_adres(x.x) || lcd_zn.to(x.a, x.b, x.x) || !eks_zgoda(x.a, x.b, x.x)) return 0;
    wej_e.wy = a == A_WYJ_NOGI;
    wej_e.rodzaj = Urzadzenia::jaki(x.x);
    if (!wej_e.rodzaj) {
      MiekkieI2C m(x.a, x.b);
      wej_e.rodzaj = WejI2C::poznaj(m, x.x);
    }
    // przy wyjściach nie zgadujemy: zły układ to zapis w złe miejsce
    if (!wej_e.rodzaj && wej_e.wy) return koc.log(pogoda::K_UWAGA, TL("Ekspander: nie wiem, jaki to uklad. Odlacz jego wejscia i sprobuj jeszcze raz.")), 0;
    if (!wej_e.rodzaj) wej_e.rodzaj = UW_PCF8574;
    return E_WEJNOGI;
  }
  auto dodane = [](int i, int skad) {
    if (i < 0) return koc.log(pogoda::K_UWAGA, TL("Wejscia: brak miejsca (najwyzej 8)")), 0;
    wej_e.i = i, wej_e.skad = skad;
    wej.zapisz();
    return (int) E_WEJ1;
  };
  if (a == A_WEJ_RUCH35) return dodane(wej.l.dodaj({UW_PIN, 35, 0, 0}, 0, WR_RUCH), E_WEJ);
  if (a >= A_WEJ_N0 && a < A_WEJ_N0 + 16 && dht8_l.znajdz(dht8_l.uklad(urz_e.x.a, urz_e.x.b, urz_e.x.x), a - A_WEJ_N0) >= 0) return 0;
  if (a >= A_WEJ_N0 && wej_e.wy) {
    const Urz &x = urz_e.x;
    const int n = a - A_WEJ_N0;
    int i = wyj.l.znajdz(wyj.l.uklad(x.a, x.b, x.x), n);
    if (i < 0) {
      if (wej.l.znajdz(wej.l.uklad(x.a, x.b, x.x), n) >= 0) return 0;
      i = wyj.l.dodaj({wej_e.rodzaj, x.a, x.b, x.x}, n);
      if (i < 0) return koc.log(pogoda::K_UWAGA, TL("Wyjscia: brak miejsca (najwyzej 8)")), 0;
      wyj.zapisz();
    }
    return wyj_e = i, (int) E_WYJ1;
  }
  if (a >= A_WEJ_N0) {
    const Urz &x = urz_e.x;
    if (wyj.l.znajdz(wyj.l.uklad(x.a, x.b, x.x), a - A_WEJ_N0) >= 0) return 0;
    const int k = wej.l.uklad(x.a, x.b, x.x), i = wej.l.znajdz(k, a - A_WEJ_N0);
    if (i >= 0) return wej_e.i = i, wej_e.skad = E_WEJNOGI, E_WEJ1;
    return dodane(wej.l.dodaj({wej_e.rodzaj, x.a, x.b, x.x}, a - A_WEJ_N0, WR_DRZWI), E_WEJNOGI);
  }
  if (a >= A_WEJ_I0) return wej_e.i = a - A_WEJ_I0, wej_e.skad = E_WEJ, wej.l.jest(wej_e.i) ? (int) E_WEJ1 : 0;
  const int i = wej_e.i;
  if (!wej.l.jest(i)) return 0;
  auto &f = wej.l.z.w[i].flagi;
  if (a >= A_WEJ_ROD0) wej.l.ustaw_rodzaj(i, a - A_WEJ_ROD0);
  else if (a == A_WEJ_ODWR) f ^= WF_JEDEN, wej.l.zeruj(i);
  else if (a == A_WEJ_KOM) f ^= WF_KOMUNIKAT;
  else if (a == A_WEJ_EKR) f ^= WF_EKRAN;
  else if (a == A_WEJ_USUN) return wej.usun(i), wej_e.skad;
  else if (a == A_WEJ_NAZWA) {
    wpis_otworz(W_WEJSCIE, i);
    wpis.wroc = E_WEJ1;
    wpis.t = wej.l.z.w[i].nazwa;
    return E_WPIS;
  }
  wej.zapisz();
  return E_WEJ1;
}

// zmiana stanu: dziennik i wiadomość na ekranach modułów
inline void wej_zdarzenie(int i, int stan, bool pierwszy) {
  if (stan < 0) return;
  const auto &w = wej.l.z.w[i];
  const bool woda = w.rodzaj == WR_ZALANIE;
  const std::string t = std::string(w.nazwa) + ": " + TL(wej.l.stan_txt(i));
  if (w.rodzaj != WR_RUCH && w.rodzaj != WR_PRZYCISK && (!pierwszy || (woda && stan))) koc.log(woda && stan ? pogoda::K_ALARM : pogoda::K_INFO, t);
  if (!stan || !(w.flagi & WF_KOMUNIKAT) || (pierwszy && !woda)) return;
  static uint32_t ost[WejLista::ILE] = {};
  const uint32_t ms = esphome::millis();
  if (ost[i] && ms - ost[i] < 60000) return;  // styk, który się waha, nie zasypie ekranów
  ost[i] = ms | 1;
  wiadomosci.nadaj(esp_random() | 1, t, WIAD_OK, 60, ms);
}

}  // namespace kolaj
#endif
