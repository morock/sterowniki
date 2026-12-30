#pragma once
// Ekran "Nasluch CAN" (v0.89), wlaczany przez ekrany.h wewnatrz namespace kolaj. Dane: can_sluch.h.
#ifdef Z_CAN
struct CanEkran {
  static const int W = 10;
  lv_obj_t *w[W][3] = {}, *stan = nullptr, *zapis = nullptr;
  int strona = 0;
};
inline CanEkran can_e;
inline void buduj_can(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  const int str = can_e.strona;
  can_e = {};
  can_e.strona = str;
  can_e.stan = u_opis(l, "", 0xE0E6EC);
  lv_obj_t *r = u_rzad(l, 30);
  lv_obj_set_style_pad_column(r, 4, 0);
  auto klawisz = [&](const char *n, int a, int szer, uint32_t kol) { lv_obj_set_size(u_przycisk(r, n, akcja_cb, LV_EVENT_CLICKED, a, kol, F12), szer, 30); };
  klawisz(can.wl() ? "Stop" : "Sluchaj", A_CAN_WL, 72, can.wl() ? 0xB23A3A : 0x2E7D32);
  klawisz(can.zapisuje() ? "Koniec zapisu" : "Zapis na SD", A_CAN_ZAPIS, 96, can.zapisuje() ? 0xB23A3A : 0x2E7D32);
  klawisz("Znacznik", A_CAN_ZNAK, 70, 0);
  klawisz("Dalej", A_CAN_STRONA, 52, 0);
  can_e.zapis = u_opis(l, "", 0xC8D0D8);
  if (can.wl())
    for (auto &w : can_e.w) {
      r = u_rzad(l, 17);
      w[0] = u_napis_xy(r, 2, 0, "", F12, 0x8FD3FF);
      w[1] = u_napis_xy(r, 66, 0, "", F12, 0xFFFFFF);
      w[2] = u_napis_xy(r, 254, 0, "", F12, 0x8A949E);
      for (lv_obj_t *x : w) lv_obj_add_flag(x, LV_OBJ_FLAG_IGNORE_LAYOUT);
      lv_label_set_recolor(w[1], true);
    }
  r = u_rzad(l, 30);
  lv_obj_set_style_pad_column(r, 4, 0);
  klawisz(can.u.zmiany ? "Zapis: tylko zmiany" : "Zapis: wszystko", A_CAN_ZMIANY, 149, 0);
  klawisz(can.u.sam ? "Zapis po starcie: tak" : "Zapis po starcie: nie", A_CAN_SAM, 149, can.u.sam ? 0x1E88E5 : 0);
  u_opis(l, "Modul VP230 (SN65HVD230): 3V3 i GND z CN1, CRX do IO35 (zlacze P3), CTX do 3.3V, CANH i CANL do auta. Rezystor 120 om na module wylutuj.");
  u_opis(l, "Zolte bajty zmienily sie przed chwila. Znacznik zapisuje chwile, np. gdy naciskasz hamulec. Pliki can-0001.log na karcie, w katalogu pomiary, otwiera program SavvyCAN.");
  if (!kui.ssid.empty()) u_opis(l, "Podglad w przegladarce: adres modulu z dopiskiem /can", 0x8FD3FF);
}
inline void odswiez_can() {
  if (!can_e.stan) return;
  u_txt(can_e.stan, can.stan());
  u_kolor(can_e.stan, can.jest() ? 0x9BE38F : can.wl() || can.blad ? 0xFFD166 : 0xC8D0D8);
  if (can.zapisuje()) u_txt(can_e.zapis, can.plik() + esphome::str_sprintf("   ramek %u, %u kB, znacznikow %d", (unsigned) can.w_pliku, (unsigned) can.plik_kb(), can.znacznik));
  else u_txt(can_e.zapis, can.wl() && can.blad ? TL(can.blad) : TL("Bez zapisu"));
  if (!can_e.w[0][0] || !can.t) return;
  const CanTabela &t = *can.t;
  if (can_e.strona * CanEkran::W >= std::max(1, t.n)) can_e.strona = 0;
  for (int i = 0; i < CanEkran::W; i++) {
    const int k = can_e.strona * CanEkran::W + i;
    if (k >= t.n) {
      for (lv_obj_t *x : can_e.w[i]) u_txt(x, "");
      continue;
    }
    const CanWpis &x = t.w[k];
    std::string b;
    char z[24];
    bool zolty = false;
    for (int j = 0; j < x.dl; j++) {  // #RRGGBB tekst# = kolor w napisie LVGL
      const bool swiezy = x.zm[j] < 2;
      if (swiezy != zolty) b += zolty ? "# " : "#FFD166 ", zolty = swiezy;
      snprintf(z, sizeof(z), "%02X ", x.d[j]);
      b += z;
    }
    if (zolty) b += "#";
    u_txt(can_e.w[i][0], can_nr(x.id));
    if (b != lv_label_get_text(can_e.w[i][1])) lv_label_set_text(can_e.w[i][1], b.c_str());
    u_txt(can_e.w[i][2], esphome::str_sprintf("%u/s", (unsigned) x.hz));
  }
}
inline void can_akcja(int a) {
  if (a == A_CAN_WL) can.przelacz();
  else if (a == A_CAN_ZAPIS) can.zapis();
  else if (a == A_CAN_ZNAK) can.postaw_znacznik();
  else if (a == A_CAN_ZMIANY) can.zmiany();
  else if (a == A_CAN_SAM) can.sam();
  else if (a == A_CAN_STRONA) can_e.strona++;
  if (a == A_CAN_ZNAK || a == A_CAN_STRONA) return odswiez_can();
  lv_async_call(przebuduj, nullptr);
}
#endif
