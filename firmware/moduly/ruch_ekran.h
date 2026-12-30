#pragma once
// Ekran "Kompas i przechyl" (v0.88), wlaczany przez ekrany.h wewnatrz namespace kolaj. Dane: ruch.h.
#ifdef Z_BME
struct RuchEkran {
  lv_obj_t *roza = nullptr, *w[4] = {}, *stan = nullptr;
  uint8_t zwrot = 0;
};
inline RuchEkran ruch_e;
inline const char *strona_swiata(float k) {
  static const char *const S[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return S[(int) lroundf(k / 45) & 7];
}
// róża z kierunkiem u góry; w środku kropka przechyłu (poziom = środek)
inline void ruch_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const float cx = (a.x1 + a.x2) / 2.0f, cy = (a.y1 + a.y2) / 2.0f, r = (a.y2 - a.y1) / 2.0f - 5;
  auto linia = [&](float k, float r1, float r2, int gr, uint32_t kol) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = barwa(kol), d.width = gr, d.round_start = d.round_end = 1;
    const float s = sinf(k / 57.29578f), c = -cosf(k / 57.29578f);
    d.p1.x = cx + s * r1, d.p1.y = cy + c * r1, d.p2.x = cx + s * r2, d.p2.y = cy + c * r2;
    lv_draw_line(l, &d);
  };
  const float k = ruch.kier;
  if (ruch.kompas()) {
    const float o = std::isnan(k) ? 0 : k;
    for (int i = 0; i < 24; i++) linia(i * 15 - o, r - (i % 6 ? 5 : 9), r, i % 6 ? 1 : 2, i % 6 ? 0x8A949E : 0xFFFFFF);
    static const char *const N[4] = {"N", "E", "S", "W"};
    for (int i = 0; i < 4; i++) {
      const float t = (i * 90 - o) / 57.29578f;
      wyk_napis(l, cx + sinf(t) * (r - 19) - 10, cy - cosf(t) * (r - 19) - 7, 20, LV_TEXT_ALIGN_CENTER, N[i], i ? 0xC8D0D8 : 0xFF8A80);
    }
    linia(0, r - 14, r + 3, 4, 0xFFD166);
  } else {
    for (int i = 0; i < 36; i++) linia(i * 10, r - 2, r, 2, 0x8A949E);
  }
  if (ruch.zyro() && !std::isnan(ruch.p.bok)) {
    const float s = r * 0.55f / 30;  // 30 stopni = brzeg wewnętrznego pola
    auto og = [](float x) { return std::min(30.0f, std::max(-30.0f, x)); };
    const int x = cx + og(ruch.p.bok) * s, y = cy - og(ruch.p.przod) * s;
    const bool duzo = fabsf(ruch.p.bok) > 20 || fabsf(ruch.p.przod) > 20;
    wyk_prost(l, cx - 14, cy, cx + 14, cy, 0x56606B);
    wyk_prost(l, cx, cy - 14, cx, cy + 14, 0x56606B);
    wyk_prost(l, x - 4, y - 4, x + 4, y + 4, duzo ? 0xFF8060 : 0x9BE38F);
  }
}
inline const char *buduj_ruch(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  ruch_e = {};
  ruch_e.zwrot = ruch.zwrot;
  if (!ruch.jest()) {
    u_opis(l, "Nie widze kompasu ani zyroskopu. Modul szuka ich sam co 30 sekund.", 0xFFD166);
    u_opis(l, "Kompas GY-271 albo zyroskop MPU6050 (GY-521), 3.3V: SDA do IO27, SCL do IO22, razem z czujnikiem cisnienia.");
    return TL("Kompas i przechyl");
  }
  lv_obj_t *r = u_rzad(l, 132);
  ruch_e.roza = u_pole(r, &st_karta);
  lv_obj_set_size(ruch_e.roza, 134, 132);
  lv_obj_add_event_cb(ruch_e.roza, ruch_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_t *k = u_pole(r, &st_karta);
  lv_obj_set_size(k, 164, 132);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_SCROLLABLE);
  if (ruch.kompas()) {
    ruch_e.w[0] = u_napis_xy(k, 0, -2, "--", &pogoda::cyfry_28, 0xFFFFFF);
    ruch_e.w[1] = u_napis_xy(k, 92, 2, "", &lv_font_montserrat_20, 0xFFD166);
  } else {
    u_napis_xy(k, 0, 0, "Bez kompasu", F12, 0x8A949E);
  }
  ruch_e.w[2] = u_napis_xy(k, 0, 34, "", F12, 0xFFFFFF);
  lv_obj_set_width(ruch_e.w[2], 152);
  lv_label_set_long_mode(ruch_e.w[2], LV_LABEL_LONG_WRAP);
  ruch_e.stan = u_opis(l, "", 0xC8D0D8);
  if (ruch.kompas()) {
    static const Przycisk P[3] = {{"Kalibruj", A_RUCH_KAL, 0}, {"Polnoc / GPS", A_RUCH_N, 0}, {"Odwroc", A_RUCH_ODWR, 0}};
    u_menu(l, P, 3, 28, F12);
  }
  if (ruch.drugi()) u_przycisk_szer(l, (std::string(TL("Kompas: ")) + ruch.uklad() + TL(", zmien na ") + ruch.drugi()).c_str(), LV_EVENT_CLICKED, A_RUCH_DRUGI, 0, F12);
  if (ruch.zyro()) {
    static const Przycisk P[2] = {{"Tu jest poziom", A_RUCH_POZIOM, 0}, {"Obroc przod", A_RUCH_OBROC, 0}};
    u_menu(l, P, 2, 28, F12);
  }
  if (ruch.kompas())
    u_opis(l, "Kompas ma lezec plasko, z dala od glosnika i zelaza. Kalibracja: stuknij Kalibruj i powoli obroc go dwa razy dookola "
              "(w aucie: zrob kolko). Polnoc / GPS: w jezdzie bierze kierunek z GPS, na postoju zapamietuje, ze teraz wskazuje polnoc. "
              "Odwroc: gdy przy skrecie w prawo stopnie maleja.");
  if (ruch.zyro()) u_opis(l, "Tu jest poziom: stuknij, gdy auto stoi na plaskim. Obroc przod: gdy przod i bok sa zamienione. g = sila przy hamowaniu i w zakrecie.");
  return TL("Kompas i przechyl");
}
inline void odswiez_ruch() {
  if (ruch_e.zwrot != ruch.zwrot) {
    ruch_e.zwrot = ruch.zwrot;
    lv_async_call(przebuduj, nullptr);
    return;
  }
  if (!ruch_e.roza) return;
  if (ruch_e.w[0]) {
    const bool n = std::isnan(ruch.kier);
    u_txt(ruch_e.w[0], n ? std::string("--") : esphome::str_sprintf("%.0f°", ruch.kier >= 359.5f ? 0 : ruch.kier));
    u_txt(ruch_e.w[1], n ? "" : strona_swiata(ruch.kier));
  }
  if (ruch.zyro()) {
    const Przechyl &p = ruch.p;
    u_txt(ruch_e.w[2], std::isnan(p.przod) ? std::string("--") :
                       esphome::str_sprintf("Przod %+.0f°   bok %+.0f°\nPrzeciazenie %.2f g\nNajwiecej %.2f g\nObrot %.0f°/s", p.przod, p.bok, hypotf(p.gp, p.gb), ruch.max_g, p.obrot));
  } else {
    u_txt(ruch_e.w[2], TL("GY-271 to sam kompas.\nPrzechyl i przeciazenia pokaze zyroskop MPU6050 na tych samych przewodach."));
  }
  if (ruch.kalibruje) {
    u_txt(ruch_e.stan, esphome::str_sprintf("Obracaj powoli dookola, jeszcze %d s", ruch.zostalo));
    u_kolor(ruch_e.stan, 0xFFD166);
  } else {
    u_txt(ruch_e.stan, ruch.wynik ? TL(ruch.wynik) : !ruch.kompas() ? "MPU6050" : ruch.skalibrowany() ? ruch.uklad() : TL("Kompas bez kalibracji: kierunek jest orientacyjny"));
    u_kolor(ruch_e.stan, ruch.kompas() && !ruch.skalibrowany() ? 0xFFD166 : 0xC8D0D8);
  }
  lv_obj_invalidate(ruch_e.roza);
}
inline void ruch_akcja(int a) {
  ruch.wynik = nullptr;
  if (a == A_RUCH_KAL) ruch.kalibracja();
  else if (a == A_RUCH_DRUGI) ruch.zmien();
  else if (a == A_RUCH_N) {
    float k = 0;
    #ifdef Z_GPS
    if (jazda.wl() && jazda.odpowiada() && jazda.p.dobry(jazda.d) && jazda.d.predk > 15 && !std::isnan(jazda.d.kurs)) k = jazda.d.kurs;
    #endif
    ruch.wynik = k > 0 ? "Kierunek ustawiony z GPS" : "Zapamietane: tu jest polnoc";
    ruch.ustaw(k);
  } else if (a == A_RUCH_ODWR) ruch.odwroc();
  else if (a == A_RUCH_POZIOM) ruch.wynik = ruch.poziom() ? "Poziom zapamietany" : "Jeszcze bez odczytu";
  else if (a == A_RUCH_OBROC) ruch.obroc();
  odswiez_ruch();
}
#endif
