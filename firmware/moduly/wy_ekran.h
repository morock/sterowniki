#pragma once
// Ekrany wyjść (v0.94): lista z włącznikami i ustawienia jednego wyjścia. Nogę wybiera się na ekranie z we_ekran.h.
#ifdef Z_BME
#include "wy_i2c.h"

namespace kolaj {

inline int wyj_e = 0;                // otwarte wyjście
inline lv_obj_t *wyj_stan = nullptr;

inline std::string wyj_txt(int i) {
  if (!wyj.l.gotowe(i)) return TL("wybierz stan");
  if (!wyj.dziala(wyj.l.z.w[i].uk - 1)) return TL("nie odpowiada");
  return TL(wyj.l.wl[i] ? "wlaczone" : "wylaczone");
}
inline void buduj_wyj(lv_obj_t *l) {
  for (int i = 0; i < WyjLista::ILE; i++) {
    if (!wyj.l.jest(i)) continue;
    lv_obj_t *r = u_rzad(l, 42);
    const bool g = wyj.l.gotowe(i);
    u_kafel_opis(r, 224, 42, wyj.l.z.w[i].nazwa, wyj_txt(i), g ? A_WYJ_K0 + i : A_WYJ_I0 + i, wyj.l.wl[i]);
    lv_obj_set_size(u_przycisk(r, LV_SYMBOL_SETTINGS, akcja_cb, LV_EVENT_CLICKED, A_WYJ_I0 + i, 0, &lv_font_montserrat_16), 74, 42);
  }
  if (!wyj.wl()) u_opis(l, "Nic tu jeszcze nie ma.");
  else u_opis(l, "Dotknij nazwy, zeby wlaczyc albo wylaczyc. Po restarcie modulu wszystko jest wylaczone.", 0xC8D0D8);
  u_przycisk_szer(l, "Dodaj z ekspandera", LV_EVENT_CLICKED, A_URZ, 0, &lv_font_montserrat_12);
  u_opis(l, "Dotknij ekspandera na liscie, potem: Wyjscia. W Home Assistancie nowe wyjscie pojawi sie po restarcie modulu.");
  u_opis(l, "Gdy modul sie zawiesi, ekspander trzyma ostatni stan. Nie podlaczaj grzalek, bram ani niczego, co bez dozoru moze zrobic szkode.", 0xFFD166);
}
inline void odswiez_wyj1() {
  if (!wyj_stan || !wyj.l.jest(wyj_e)) return;
  u_txt(wyj_stan, std::string(TL("Teraz: ")) + wyj_txt(wyj_e));
  u_kolor(wyj_stan, wyj.l.wl[wyj_e] ? 0xFFD166 : 0xFFFFFF);
}
inline void buduj_wyj1(lv_obj_t *l) {
  const int i = wyj_e;
  if (!wyj.l.jest(i)) return;
  const auto &w = wyj.l.z.w[i];
  const auto &u = wyj.l.z.uk[w.uk - 1];
  lv_obj_t *k = u_karta(l, w.nazwa, 0x8FD3FF);
  wyj_stan = u_napis(k, "", &lv_font_montserrat_16, 0xFFFFFF);
  lv_obj_null_on_delete(&wyj_stan);
  u_opis(k, esphome::str_sprintf("%s, %s 0x%02X. Home Assistant: Wyjscie %d", noga_txt(u.rodzaj, w.noga).c_str(), uw_nazwa(u.rodzaj), (unsigned) u.adres, i + 1).c_str());
  auto para = [&](const char *a, int aa, uint32_t ka, const char *b, int ab, uint32_t kb) {
    lv_obj_t *r = u_rzad(l, 34);
    lv_obj_set_size(u_przycisk(r, a, akcja_cb, LV_EVENT_CLICKED, aa, ka, &lv_font_montserrat_12), 149, 34);
    lv_obj_set_size(u_przycisk(r, b, akcja_cb, LV_EVENT_CLICKED, ab, kb, &lv_font_montserrat_12), 149, 34);
  };
  const bool g = wyj.l.gotowe(i), jeden = w.flagi & YF_JEDEN;
  if (!g) u_opis(l, "Jaki stan wlacza przekaznik? Zwykle niski (0): zworka L albo opis low level trigger. Zworka H to wysoki (1). Do wyboru noga zostaje nietknieta.", 0xFFD166);
  else u_przycisk_szer(l, wyj.l.wl[i] ? "Wylacz" : "Wlacz", LV_EVENT_CLICKED, A_WYJ_K0 + i, 0x2E7D32);
  para("Wlacza: niski (0)", A_WYJ_NISKI, g && !jeden ? 0x1E88E5 : 0, "Wlacza: wysoki (1)", A_WYJ_WYSOKI, g && jeden ? 0x1E88E5 : 0);
  if (g && jeden && u.rodzaj != UW_MCP) u_opis(l, "PCF daje przy 1 bardzo maly prad i ma 1 zaraz po wlaczeniu zasilania. Taki przekaznik moze nie zadzialac albo wlaczyc sie na chwile.", 0xFFD166);
  static const char *const CZAS[WY_CZASOW] = {"Samo gasnie: nie", "Samo gasnie: 1 s", "Samo gasnie: 10 s", "Samo gasnie: 1 min", "Samo gasnie: 10 min", "Samo gasnie: 1 h"};
  para(CZAS[w.czas], A_WYJ_CZAS, 0, "Nazwa", A_WYJ_NAZWA, 0);
  u_przycisk_szer(l, "Usun (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_WYJ_USUN, 0xB23A3A, &lv_font_montserrat_12);
  odswiez_wyj1();
}
// wynik: ekran do otwarcia, 0 = żaden
inline int wyj_akcja(int a) {
  if (a >= A_WYJ_K0) {
    const int i = a - A_WYJ_K0;
    wyj.ustaw(i, !wyj.l.wl[i]);
    return kui.otwarty == E_WYJ1 ? (int) E_WYJ1 : (int) E_WYJ;
  }
  if (a >= A_WYJ_I0) return wyj_e = a - A_WYJ_I0, wyj.l.jest(wyj_e) ? (int) E_WYJ1 : 0;
  const int i = wyj_e;
  if (!wyj.l.jest(i)) return 0;
  if (a == A_WYJ_USUN) return wyj.usun(i), (int) E_WYJ;
  if (a == A_WYJ_NAZWA) {
    wpis_otworz(W_WEJSCIE, 100 + i);
    wpis.wroc = E_WYJ1;
    wpis.t = wyj.l.z.w[i].nazwa;
    return E_WPIS;
  }
  if (a == A_WYJ_CZAS) {
    wyj.l.z.w[i].czas = (wyj.l.z.w[i].czas + 1) % WY_CZASOW, wyj.l.od[i] = esphome::millis();
    wyj.zapisz();
  } else {
    wyj.stan_wl(i, a == A_WYJ_WYSOKI);
  }
  return E_WYJ1;
}

}  // namespace kolaj
#endif
