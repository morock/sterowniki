#pragma once
// =====================================================================
//  Ekrany licznika (v0.84): licznik.h, licznik_we.h
//  Wejście: Menu -> Licznik (gdy włączony) albo Ustaw funkcje -> Licznik. Dołączany z ekrany.h.
// =====================================================================
#ifdef Z_LICZNIK

inline int lic_nr = 0;            // który licznik jest otwarty
inline bool lic_glowny = false;   // otwarty z kafelka: "Wroc" prowadzi na ekran główny
inline int lic_skad = E_MENU;
inline bool lic_dom = false;      // v0.87: licznik jest ekranem głównym, jego ekrany wracają prosto tam
inline int lic_gl_nr = 0;         // który licznik jest na ekranie głównym
inline float lic_x = 0;           // ilość wpisywana przy kalibracji (bazowa) i tankowaniu (bazowa)
inline bool lic_waga = false;     // kalibracja paliwa na wadze, w gramach
inline int lic_dzien = 0;         // wybrany dzień na wykresie, 0 = dziś
inline uint32_t lic_syg_imp = 0;
inline int lic_t_etap = 0;         // wybrany etap testu miernikiem
inline Licznik &lic() { return liczniki[lic_nr]; }

inline std::string lic_nazwa(int i) {
  const char *n = kafle.nazwa(KF_LICZ1 + i);
  if (*n) return n;
  return liczniki[i].wl() ? TL(LP_TXT[liczniki[i].u.profil]) : TL("Licznik");
}
inline std::string lic_klopot(int i) {
  const auto s = lic_we.stan[i];
  const int g = LicWejscia::gpio(liczniki[i].u.zrodlo);
  return s == LicWejscia::WE_ZAJETY      ? esphome::str_sprintf("IO%d jest zajete", g)
         : s == LicWejscia::WE_EKSPANDER ? std::string(TL("ekspander nie odpowiada"))
         : s == LicWejscia::WE_MIERNIK ? std::string(TL("miernik INA nie odpowiada"))
         : s == LicWejscia::WE_BURZA     ? std::string(TL("za duzo zaklocen na wejsciu")) : std::string();
}
inline std::string lic_teraz(const Licznik &l) {
  if (l.u.zrodlo == LZ_KLAWISZ) return "--";
  if (l.u.sposob == LS_PRACA && l.u.jm == LJ_GODZ) return l.na_s > 0 ? TL("pracuje") : TL("stoi");
  return lic_tempo(l.u.jm, l.na_s);
}
inline std::string lic_zl(float x) { return std::isnan(x) ? std::string() : esphome::str_sprintf("%.2f zl", x); }
// "l", "kg"... za co podana jest cena i zbiornik
inline const char *lic_duza(const Licznik &l) { return LJ_DUZA[l.u.jm]; }

// kafelek obok zegara
inline void karta_licznika(Karta &k, int i) {
  const Licznik &l = liczniki[i];
  k.akcja = A_LIC_OTW0 + i;
  if (!l.wl()) return;
  const bool zle = !lic_klopot(i).empty();
  const std::string w = lic_ile(l.u.jm, l.s.dni[0]);
  k.o = zle ? TL("sprawdz") : l.na_s > 0 ? lic_teraz(l) : std::string(TL("dzis"));
  k.w = w;
  k.kw = zle ? 0xFFD166 : 0xFFFFFF;
}

// ---------------------------------------------------------------------
//  Lista liczników
// ---------------------------------------------------------------------
inline void buduj_liczniki(lv_obj_t *l) {
  for (int i = 0; i < LICZNIKOW; i++) {
    lv_obj_t *k = u_kafel(l, 0, 0, 100, 54, A_LIC_OTW0 + i);
    lv_obj_set_width(k, lv_pct(100));
    lv_obj_align(u_napis(k, liczniki[i].wl() ? lic_nazwa(i).c_str() : esphome::str_sprintf("Licznik %d: wylaczony", i + 1).c_str(), &lv_font_montserrat_16, 0xFFFFFF), LV_ALIGN_LEFT_MID, 2, -11);
    lv_obj_align(kui.wart[i * 2] = u_napis(k, "", &lv_font_montserrat_12, 0xC8D0D8), LV_ALIGN_LEFT_MID, 2, 11);
    lv_obj_align(kui.wart[i * 2 + 1] = u_napis(k, "", &lv_font_montserrat_20, 0xFFFFFF), LV_ALIGN_RIGHT_MID, -4, 0);
  }
  u_opis(l, "Dwa liczniki moga pracowac naraz, np. benzyna i LPG albo woda i prad. Kafelek obok zegara: Ustawienia, Modul, Uklad kafelkow.");
}
inline void odswiez_liczniki() {
  for (int i = 0; i < LICZNIKOW; i++) {
    const Licznik &l = liczniki[i];
    const std::string z = l.wl() ? lic_klopot(i) : std::string();
    u_txt(kui.wart[i * 2], !l.wl() ? std::string(TL("dotknij, zeby wybrac, co liczyc")) : z.empty() ? TL("teraz ") + lic_teraz(l) + TL("   razem ") + lic_ile(l.u.jm, l.s.razem) : z);
    u_kolor(kui.wart[i * 2], z.empty() ? 0xC8D0D8 : 0xFFD166);
    u_txt(kui.wart[i * 2 + 1], l.wl() ? lic_ile(l.u.jm, l.s.dni[0]) : std::string());
  }
}

// ---------------------------------------------------------------------
//  Co liczymy: profile
// ---------------------------------------------------------------------
inline void buduj_licprofil(lv_obj_t *l) {
  const Licznik &x = lic();
  const bool dane = x.wl() && x.s.razem > 0;
  u_opis(l, dane ? "Zmiana zeruje ten licznik. Przytrzymaj wybrany klawisz." : "Profil ustawi jednostke i sposob liczenia.", dane ? 0xFFD166 : 0xC8D0D8);
  static const uint8_t KOL[LP_ILE] = {LP_MIERNIK, LP_KOCIOL, LP_POJAZD, LP_WEBASTO, LP_GENERATOR, LP_PALNIK, LP_PRAD, LP_WODA, LP_GAZ, LP_DROGA, LP_RECZNY, LP_WLASNY, LP_WYL};
  lv_obj_t *r = nullptr;
  for (int i = 0; i < LP_ILE; i++) {
    if (i % 3 == 0) r = u_rzad(l, 38);
    lv_obj_set_size(u_przycisk(r, LP_TXT[KOL[i]], akcja_cb, dane ? LV_EVENT_LONG_PRESSED : LV_EVENT_CLICKED, A_LIC_PROF0 + KOL[i], x.u.profil == KOL[i] ? 0x1E88E5 : 0, &lv_font_montserrat_14), 98, 38);
  }
}

// ---------------------------------------------------------------------
//  Licznik
// ---------------------------------------------------------------------
// --- licznik ze źródłem INA: bieżące wartości, 4 minuty wykresu, Ah i Wh (v0.86) ---
inline void lic_podzialka(lv_layer_t *l, const lv_area_t &a, float hi, int y0, int y1) {  // góra i dół zakresu
  wyk_napis(l, a.x1 + 2, y0 - 6, 50, LV_TEXT_ALIGN_LEFT, lic_tempo(LJ_AH, hi / 3600).c_str(), 0x8A949E);
  wyk_napis(l, a.x1 + 3, y1 - 8, 40, LV_TEXT_ALIGN_LEFT, "0", 0x8A949E);
  wyk_prost(l, a.x1 + 52, y0, a.x2 - 4, y0, 0x2C3642);
  wyk_prost(l, a.x1 + 46, y1 + 1, a.x2 - 4, y1 + 1, 0x56606B);
}
inline void ina_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const auto &w = lic_we.wyk[lic_nr];
  float hi = 0;
  for (float x : w)
    if (!std::isnan(x)) hi = std::max(hi, x);
  const int y0 = a.y1 + 8, y1 = a.y2 - 7, x0 = a.x1 + 48;
  if (hi <= 0) return wyk_napis(l, a.x1 + 4, (a.y1 + a.y2) / 2 - 8, 220, LV_TEXT_ALIGN_LEFT, TL("wykres za chwile"), 0x8A949E);
  hi *= 1.1f;
  lic_podzialka(l, a, hi, y0, y1);
  const int n = (int) w.size();
  for (int k = 0; k < n; k++) {
    const float x = w[(lic_we.wyk_i[lic_nr] + k) % n];
    if (std::isnan(x)) continue;
    const int px = x0 + k * 2, py = y1 - (int) lroundf(std::max(0.0f, x) / hi * (y1 - y0));
    wyk_prost(l, px, py, px + 1, y1, 0x24507A);
    wyk_prost(l, px, py, px + 1, py + 1, 0x4FA3FF);
  }
}
inline const char *buduj_ina(lv_obj_t *l, bool glowny) {  // glowny: ekran główny, klawisze są na dole osobno
  const lv_font_t *F12 = &lv_font_montserrat_12;
  kui.a[2] = u_opis(l, "", 0xFFD166);
  lv_obj_t *k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), 30);
  lv_obj_align(kui.wart[0] = u_napis(k, "", &lv_font_montserrat_20, 0xFFFFFF), LV_ALIGN_LEFT_MID, 2, 0);
  lv_obj_align(kui.wart[1] = u_napis(k, "", &lv_font_montserrat_16, 0xC8D0D8), LV_ALIGN_CENTER, 6, 0);
  lv_obj_align(kui.wart[2] = u_napis(k, "", &lv_font_montserrat_16, 0xC8D0D8), LV_ALIGN_RIGHT_MID, -4, 0);
  kui.a[1] = k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), 62);
  lv_obj_add_event_cb(k, ina_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), 40);
  kui.wart[3] = u_napis_xy(k, 0, -3, "", F12, 0xFFFFFF);
  kui.wart[4] = u_napis_xy(k, 0, 13, "", F12, 0xC8D0D8);
  if (glowny) return "";
  lv_obj_t *r = u_rzad(l, 32);
  lv_obj_set_size(u_przycisk(r, "Test", akcja_cb, LV_EVENT_CLICKED, A_LIC_TEST, 0x2E7D32), 72, 32);
  lv_obj_set_size(u_przycisk(r, "Statystyki", akcja_cb, LV_EVENT_CLICKED, A_LIC_WYK), 82, 32);
  lv_obj_set_size(u_przycisk(r, "Zeruj", akcja_cb, LV_EVENT_LONG_PRESSED, A_LIC_ZERUJ), 64, 32);
  lv_obj_set_size(u_przycisk(r, "Ustaw", akcja_cb, LV_EVENT_CLICKED, A_LIC_UST), 72, 32);
  static std::string t;
  t = esphome::str_sprintf("K%d  ", lic().ina() + 1) + lic_nazwa(lic_nr);
  return t.c_str();
}
inline std::string lic_wh(double wh) { return wh < 1 ? esphome::str_sprintf("%.0f mWh", wh * 1000) : lic_ile(LJ_KWH, wh); }
inline std::string lic_ma(float x) { return std::isnan(x) ? std::string("--") : lic_tempo(LJ_AH, x / 3600); }
inline void odswiez_ina() {
  const Licznik &x = lic();
  const std::string z = lic_klopot(lic_nr);
  u_txt(kui.a[2], z);
  if (kui.a[2]) (z.empty() ? lv_obj_add_flag : lv_obj_remove_flag)(kui.a[2], LV_OBJ_FLAG_HIDDEN);
  const float ma = lic_we.ma[lic_nr], v = lic_we.volt[lic_nr];
  u_txt(kui.wart[0], lic_ma(ma));
  u_txt(kui.wart[1], std::isnan(v) ? std::string("--") : esphome::str_sprintf("%.2f V", v));
  u_txt(kui.wart[2], std::isnan(v) ? std::string("--") : esphome::str_sprintf("%.2f W", v * ma / 1000));
  u_txt(kui.wart[3], TL("Zuzyte ") + lic_ile(LJ_AH, x.mah_od_zera()) + " / " + lic_wh(x.wh_od_zera()) + TL("   w czasie ") + trwa(x.s.praca));
  u_txt(kui.wart[4], TL("min ") + lic_ma(x.imin) + TL("   srednio ") + lic_ma(x.srednio_ma()) + TL("   max ") + lic_ma(x.imax));
  if (kui.a[1]) lv_obj_invalidate(kui.a[1]);
}

inline const char *buduj_licznik(lv_obj_t *l, bool glowny = false) {
  if (lic().ina() >= 0) return buduj_ina(l, glowny);
  const lv_font_t *F12 = &lv_font_montserrat_12, *F20 = &lv_font_montserrat_20;
  Licznik &x = lic();
  auto dwa = [&](lv_obj_t *k, int nr, const lv_font_t *f, uint32_t kol, int h) {
    lv_obj_t *r = u_rzad(k, h);
    kui.wart[nr] = u_napis(r, "", f, kol);
    lv_obj_set_flex_grow(kui.wart[nr], 1);
    kui.wart[nr + 1] = u_napis(r, "", f, kol);
  };
  kui.a[2] = u_opis(l, "", 0xFFD166);
  lv_obj_t *k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(k, 0, 0);
  dwa(k, 0, F12, 0x8FD3FF, 15);
  u_txt(kui.wart[0], TL("Teraz")), u_txt(kui.wart[1], TL("Dzis"));
  dwa(k, 2, F20, 0xFFFFFF, 25);
  dwa(k, 4, F12, 0xC8D0D8, 15);
  k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(k, 1, 0);
  dwa(k, 6, F12, 0xFFFFFF, 15);
  if (x.ma_zbiornik()) kui.bar = u_pasek(k, 8);
  if (x.ma_zbiornik() || x.u.cena > 0 || (x.paliwo() && x.u.gps)) dwa(k, 8, F12, 0xC8D0D8, 15);
  dwa(k, 10, F12, 0xC8D0D8, 15);
  if (glowny) return "";
  lv_obj_t *r = u_rzad(l, 32);
  if (x.u.zrodlo == LZ_KLAWISZ) {
    lv_obj_set_size(u_przycisk(r, "+1", akcja_cb, LV_EVENT_CLICKED, A_LIC_PLUS, 0x2E7D32, F20), 200, 32);
    lv_obj_set_size(u_przycisk(r, "-1", akcja_cb, LV_EVENT_CLICKED, A_LIC_MINUS, 0, F20), 98, 32);
    r = u_rzad(l, 32);
  }
  if (x.ma_zbiornik()) lv_obj_set_size(u_przycisk(r, x.paliwo() ? "Tankowanie" : "Zasyp", akcja_cb, LV_EVENT_CLICKED, A_LIC_TANK, 0x2E7D32), 98, 32);
  else lv_obj_set_size(u_przycisk(r, "Zeruj", akcja_cb, LV_EVENT_LONG_PRESSED, A_LIC_ZERUJ), 98, 32);
  lv_obj_set_size(u_przycisk(r, "Wykres", akcja_cb, LV_EVENT_CLICKED, A_LIC_WYK), 98, 32);
  lv_obj_set_size(u_przycisk(r, "Ustaw", akcja_cb, LV_EVENT_CLICKED, A_LIC_UST), 98, 32);
  static std::string t;
  t = lic_nazwa(lic_nr);
  return t.c_str();
}
inline void odswiez_licznik() {
  if (lic().ina() >= 0) return odswiez_ina();
  const Licznik &x = lic();
  const int j = x.u.jm;
  const std::string z = lic_klopot(lic_nr);
  const bool orient = !x.u.skal && x.u.zrodlo != LZ_KLAWISZ;
  u_txt(kui.a[2], !z.empty() ? z : orient ? std::string(TL("Wynik orientacyjny: Ustaw, potem Kalibracja.")) : std::string());
  if (kui.a[2]) (z.empty() && !orient ? lv_obj_add_flag : lv_obj_remove_flag)(kui.a[2], LV_OBJ_FLAG_HIDDEN);
  u_txt(kui.wart[2], lic_teraz(x));
  u_txt(kui.wart[3], lic_ile(j, x.s.dni[0]));
  std::string t = x.s.praca_dzis < 60 ? std::string(TL("dzis nie pracowal")) : TL("pracowal ") + trwa(x.s.praca_dzis);
  if (x.u.zrodlo == LZ_KLAWISZ) t = " ";
  if (x.u.sposob == LS_PRACA || x.u.sposob == LS_WTRYSK) {
    if (x.obroty > 0) t = esphome::str_sprintf("%.0f obr/min", x.obroty);
  }
  #ifdef Z_GPS
  if (x.u.gps && x.paliwo() && jazda.wl() && x.na_s > 0 && jazda.d.ruch_ok && jazda.d.predk > 10) t = esphome::str_sprintf("%.1f l/100 km", x.na_s * 360 / jazda.d.predk);
  #endif
  u_txt(kui.wart[4], t);
  u_txt(kui.wart[5], lic_zl(x.koszt(x.s.dni[0])));
  const float na100 = x.na_100();
  const std::string sr = std::isnan(na100) ? std::string() : esphome::str_sprintf("%.1f l/100 km", na100);
  if (x.ma_zbiornik()) {
    const float p = x.s.zostalo / x.u.zbiornik * 100, h = x.godzin_zapasu();
    u_txt(kui.wart[6], TL(x.paliwo() ? "Zbiornik" : "Zasobnik"));
    u_txt(kui.wart[7], lic_ile(j, x.s.zostalo) + " / " + lic_ile(j, x.u.zbiornik));
    u_bar(kui.bar, p, p < 15 ? 0xFF6B5E : p < 30 ? 0xFFD166 : 0x5FDC7A);
    u_txt(kui.wart[8], !std::isnan(h) ? TL("wystarczy na ok. ") + trwa((uint32_t) (h * 3600)) : x.s.zostalo <= 0 ? std::string(TL("wpisz, ile jest w zbiorniku")) : std::string(" "));
    u_txt(kui.wart[9], sr);
    u_txt(kui.wart[10], (x.s.pelna ? TL("od pelnego ") : TL("dotad ")) + lic_ile(j, x.s.od_pelna));
  } else {
    u_txt(kui.wart[6], TL("7 dni   ") + lic_ile(j, x.z_dni(7)));
    u_txt(kui.wart[7], TL("30 dni   ") + lic_ile(j, x.z_dni(30)));
    u_txt(kui.wart[8], sr.empty() ? std::string(" ") : sr);
    u_txt(kui.wart[9], lic_zl(x.koszt(x.z_dni(30))));
    u_txt(kui.wart[10], TL("od wyzerowania ") + lic_ile(j, x.s.od_zera));
  }
  u_txt(kui.wart[11], TL("razem ") + lic_ile(j, x.s.razem));
}

// ---------------------------------------------------------------------
//  Licznik jako ekran główny (v0.87, funkcja modułu "Licznik"): bez "Wroc", zębatka w rogu
// ---------------------------------------------------------------------
struct LicGl {
  int profil = -1;
  lv_obj_t *wart[12] = {}, *a1 = nullptr, *a2 = nullptr, *bar = nullptr;
};
inline LicGl lic_gl;
inline bool lic_drugi() { return liczniki[1 - lic_gl_nr].wl(); }
inline void lic_gl_nowy() {  // ekran od nowa: inny licznik albo zmieniony profil
  lv_async_call([](void *) {
    if (kui.jest != V_LICZNIK) return;
    usun_glowna();
    utworz_glowna();
    if (kui.po_budowie) kui.po_budowie();
    odswiez_glowna();
  }, nullptr);
}
inline void lic_gl_przelacz() {  // drugi licznik na ekranie głównym
  if (lic_drugi()) lic_gl_nr = 1 - lic_gl_nr;
  lic_gl_nowy();
}
inline void lic_gl_buduj(lv_obj_t *s) {
  if (!liczniki[lic_gl_nr].wl() && lic_drugi()) lic_gl_nr = 1 - lic_gl_nr;
  lic_nr = lic_gl_nr;
  lic_dom = true;
  lic_gl = {};
  lic_gl.profil = lic().u.profil;
  const lv_font_t *F14 = &lv_font_montserrat_14;
  auto klawisz = [s](const char *t, int akcja, int x, int y, int w, int h, uint32_t kol = 0, lv_event_code_t co = LV_EVENT_CLICKED) {
    lv_obj_t *b = u_przycisk(s, t, akcja_cb, co, akcja, kol);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
  };
  if (!lic().wl()) {
    lv_obj_t *t = u_napis_xy(s, 12, 60, "Licznik nie ma jeszcze ustawione,\nco ma liczyc: paliwo, wode, prad,\nwegiel, droge, baterie...", F14, 0xC8D0D8);
    lv_obj_set_width(t, 296);
    return klawisz("Wybierz, co liczyc", A_LIC_OTW0 + lic_gl_nr, 12, 130, 240, 40, 0x2E7D32);
  }
  if (lic_drugi()) {  // stuknięcie w nazwę: drugi licznik
    lv_obj_t *k = u_pole(s, &st_pusty);
    lv_obj_set_pos(k, 0, 0);
    lv_obj_set_size(k, 130, 30);
    lv_obj_add_event_cb(k, akcja_cb, LV_EVENT_CLICKED, (void *) (intptr_t) A_LIC_DRUGI);
  }
  lv_obj_t *l = u_pole(s, &st_pusty);
  lv_obj_set_pos(l, 4, 31);
  lv_obj_set_size(l, 312, 149);
  lv_obj_set_flex_flow(l, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(l, 4, 0);
  lv_obj_remove_flag(l, LV_OBJ_FLAG_SCROLLABLE);
  buduj_licznik(l, true);
  std::copy(kui.wart, kui.wart + 12, lic_gl.wart);
  lic_gl.a1 = kui.a[1], lic_gl.a2 = kui.a[2], lic_gl.bar = kui.bar;
  const Licznik &x = lic();
  const bool ina = x.ina() >= 0, reczny = x.u.zrodlo == LZ_KLAWISZ;
  if (ina) klawisz("Test", A_LIC_TEST, 4, 183, 125, 25, 0x2E7D32);
  else if (reczny) klawisz("+1", A_LIC_PLUS, 4, 183, 125, 25, 0x2E7D32);
  else if (x.ma_zbiornik()) klawisz(x.paliwo() ? "Tankowanie" : "Zasyp", A_LIC_TANK, 4, 183, 125, 25, 0x2E7D32);
  else klawisz("Zeruj", A_LIC_ZERUJ, 4, 183, 254, 25, 0, LV_EVENT_LONG_PRESSED);
  if (ina) klawisz("Zeruj", A_LIC_ZERUJ, 133, 183, 125, 25, 0, LV_EVENT_LONG_PRESSED);
  else if (reczny) klawisz("-1", A_LIC_MINUS, 133, 183, 125, 25);
  else if (x.ma_zbiornik()) klawisz("Zeruj", A_LIC_ZERUJ, 133, 183, 125, 25, 0, LV_EVENT_LONG_PRESSED);
  klawisz(ina ? "Statystyki" : "Wykres", A_LIC_WYK, 4, 211, 125, 25);
  klawisz("Ustaw", A_LIC_UST, 133, 211, 125, 25);
}
inline std::string lic_gl_obok() {  // przy wersji: ciśnienie, gdy jest czujnik
  #ifdef Z_BME
  if (bme.jest()) return esphome::str_sprintf("%.0f hPa", bme.o.hpa);
  #endif
  return TL("licznik");
}
inline void lic_gl_odswiez() {  // tylko gdy ekran główny jest na wierzchu
  if (kui.jest != V_LICZNIK) return;
  lic_nr = lic_gl_nr;
  lic_dom = true;
  u_txt(kui.nazwa, lic().wl() ? lic_nazwa(lic_nr) : std::string(TL("Licznik")));
  u_txt(kui.podnazwa, lic_drugi() ? LV_SYMBOL_REFRESH " " + lic_nazwa(1 - lic_nr) : std::string(kui.wersja) + "  " + lic_gl_obok());
  if (lic_gl.profil != lic().u.profil) return lic_gl.profil = lic().u.profil, lic_gl.wart[0] = nullptr, lic_gl_nowy();
  if (!lic_gl.wart[0]) return;
  std::copy(lic_gl.wart, lic_gl.wart + 12, kui.wart);
  kui.a[1] = lic_gl.a1, kui.a[2] = lic_gl.a2, kui.bar = lic_gl.bar;
  odswiez_licznik();
}

// ---------------------------------------------------------------------
//  Ustawienia
// ---------------------------------------------------------------------
enum LicParam { LU_PRZEL, LU_ZBIORNIK, LU_CENA, LU_SYGNAL, LU_WEJSCIE, LU_STAN, LU_AC, LU_FILTR, LU_SPOSOB, LU_JEDN, LU_WTRYSKI, LU_ZWLOKA, LU_OBR, LU_GEST, LU_GPS, LU_KANAL, LU_BOCZ, LU_NAZWA, LU_ILE, LU_KAL = 40, LU_TANK, LU_ETAP };
// przelicznik na ekranie: mnożnik z bazowej i jednostka
inline float lic_skala(const LicUst &u, std::string *jm = nullptr) {
  std::string j;
  float m = 1;
  const std::string mala = TL(LJ_MALA[u.jm]), duza = LJ_DUZA[u.jm];
  if (u.sposob == LS_IMPULSY) j = mala;
  else if (u.sposob == LS_WTRYSK) m = 60, j = mala + "/min";
  else if (u.jm == LJ_MASA && u.sposob == LS_CZAS) j = "g/s";
  else if (u.jm == LJ_GODZ) j = "x";
  else m = 3600 / lj_duza(u.jm), j = duza + "/h";
  if (jm) *jm = j;
  return m;
}
inline std::string lic_liczba(double x) {
  char b[24];
  snprintf(b, sizeof(b), "%.4g", x);
  if (strchr(b, 'e')) snprintf(b, sizeof(b), "%.0f", x);
  return b;
}
inline std::string lic_przel_txt(const LicUst &u) {
  std::string j;
  const float m = lic_skala(u, &j);
  return lic_liczba(u.przel * m) + " " + j;
}
inline const char *lic_par_nazwa(int p) {
  const LicUst &u = lic().u;
  switch (p) {
    case LU_PRZEL: return u.sposob == LS_IMPULSY ? "Na impuls" : u.sposob == LS_WTRYSK ? "Wtryskiwacz" : "Zuzycie";
    case LU_KANAL: return "Kanal mierzy";
    case LU_BOCZ: return "Rezystor pomiarowy";
    case LU_ETAP: return "Nazwa etapu";
    case LU_ZBIORNIK: return lic().ina() >= 0 ? "Pojemnosc baterii" : lic().paliwo() ? "Zbiornik" : "Zasobnik";
    case LU_CENA: return "Cena";
    case LU_SYGNAL: return "Sygnal";
    case LU_WEJSCIE: return "Wejscie";
    case LU_STAN: return "Dziala, gdy";
    case LU_AC: return "Modul 230 V AC";
    case LU_FILTR: return "Najkrotszy impuls";
    case LU_SPOSOB: return "Sposob";
    case LU_JEDN: return "Jednostka";
    case LU_WTRYSKI: return "Ile wtryskiwaczy";
    case LU_ZWLOKA: return "Zwloka otwarcia";
    case LU_OBR: return "Impulsow na obrot";
    case LU_GEST: return "Gestosc";
    case LU_GPS: return "Trasa z GPS";
    case LU_NAZWA: return "Nazwa";
    case LU_KAL: return lic_waga ? "Na wadze (g)" : "Prawdziwa ilosc";
    case LU_TANK: return "Ile dolano";
    default: return "";
  }
}
inline bool lic_par_jest(int p) {
  const LicUst &u = lic().u;
  const bool klaw = u.zrodlo == LZ_KLAWISZ;
  if (lic().ina() >= 0) return p == LU_CENA || p == LU_SYGNAL || p == LU_JEDN || p == LU_NAZWA || p == LU_KANAL || p == LU_BOCZ || (p == LU_ZBIORNIK && u.jm == LJ_AH);
  switch (p) {
    case LU_KANAL: case LU_BOCZ: return false;
    case LU_WEJSCIE: return u.zrodlo == LZ_EKSP;
    case LU_STAN: case LU_AC: case LU_FILTR: case LU_SPOSOB: return !klaw;
    case LU_WTRYSKI: case LU_ZWLOKA: return u.sposob == LS_WTRYSK;
    case LU_OBR: return u.sposob == LS_WTRYSK || u.sposob == LS_PRACA;
    case LU_GEST: case LU_GPS: return u.jm == LJ_LITRY;
    case LU_ZBIORNIK: return u.jm == LJ_LITRY || u.jm == LJ_MASA || u.jm == LJ_M3 || u.jm == LJ_SZT;
    default: return true;
  }
}
inline bool lic_par_liczba(int p) { return p <= LU_CENA || p == LU_ZWLOKA || p == LU_OBR || p == LU_GEST || p == LU_BOCZ || p == LU_KAL || p == LU_TANK; }
inline std::string lic_par_txt(int p) {
  const LicUst &u = lic().u;
  switch (p) {
    case LU_PRZEL: return lic_przel_txt(u);
    case LU_ZBIORNIK: return u.zbiornik > 0 ? lic_liczba(u.zbiornik / lj_duza(u.jm)) + " " + LJ_DUZA[u.jm] : TL("nie ma");
    case LU_KANAL: return bateria.urz(lic().ina()) ? TL("inne urzadzenie") : TL("baterie tego modulu");
    case LU_BOCZ: return lic_liczba(bateria.kan.bocz[lic().ina()] / 1000) + TL(" oma");
    case LU_CENA: return u.cena > 0 ? esphome::str_sprintf("%.2f zl/", u.cena) + LJ_DUZA[u.jm == LJ_AH ? LJ_KWH : u.jm] : TL("nie podana");
    case LU_SYGNAL: return TL(LZ_TXT[u.zrodlo]);
    case LU_WEJSCIE: return esphome::str_sprintf("P%d%d", u.wejscie / 8, u.wejscie % 8);
    case LU_STAN: return u.wysoki ? TL("jest napiecie") : TL("zwarte do GND");
    case LU_AC: return u.ac ? TL("tak") : TL("nie");
    case LU_FILTR: return lic_liczba(LIC_FILTR[u.filtr] / 1000.0) + " ms";
    case LU_SPOSOB: return TL(LS_TXT[u.sposob]);
    case LU_JEDN: return TL(LJ_TXT[u.jm]);
    case LU_WTRYSKI: return std::to_string(u.wtryski);
    case LU_ZWLOKA: return lic_liczba(u.zwloka / 1000.0) + " ms";
    case LU_OBR: return lic_liczba(u.imp_obr);
    case LU_GEST: return u.gestosc > 0 ? lic_liczba(u.gestosc) + " g/ml" : TL("nie podana");
    case LU_GPS: return u.gps ? TL("tak") : TL("nie");
    case LU_NAZWA: return lic_nazwa(lic_nr);
    default: return "";
  }
}
// wartość do poprawienia na klawiaturze
inline std::string lic_par_wpis(int p) {
  const LicUst &u = lic().u;
  if (p == LU_BOCZ) return lic_liczba(bateria.kan.bocz[lic().ina()] / 1000);
  const double x = p == LU_PRZEL ? u.przel * lic_skala(u) : p == LU_ZBIORNIK ? u.zbiornik / lj_duza(u.jm) : p == LU_CENA ? u.cena : p == LU_ZWLOKA ? u.zwloka / 1000.0
                   : p == LU_OBR ? u.imp_obr : p == LU_GEST ? u.gestosc : p == LU_TANK ? lic_x / lj_duza(u.jm) : lic_x;
  return x > 0 ? lic_liczba(x) : std::string();
}
inline std::string lic_par_jm(int p) {
  const LicUst &u = lic().u;
  std::string j;
  if (p == LU_PRZEL) lic_skala(u, &j);
  else if (p == LU_ZBIORNIK || p == LU_TANK) j = LJ_DUZA[u.jm];
  else if (p == LU_CENA) j = std::string(TL("zl/")) + LJ_DUZA[u.jm == LJ_AH ? LJ_KWH : u.jm];
  else if (p == LU_BOCZ) j = TL("omy");
  else if (p == LU_ZWLOKA) j = "ms";
  else if (p == LU_GEST) j = "g/ml";
  else if (p == LU_KAL && !lic_waga) j = LJ_MALA[u.jm];
  return j.empty() ? j : " (" + j + ")";
}
// true = przyjęte
inline void lic_t_nazwij(const std::string &t);
inline bool lic_par_ustaw(int p, std::string t) {
  Licznik &l = lic();
  LicUst &u = l.u;
  if (p == LU_ETAP) return lic_t_nazwij(t), true;
  std::replace(t.begin(), t.end(), ',', '.');
  char *k = nullptr;
  const float x = t.empty() ? 0 : strtof(t.c_str(), &k);
  if (k && *k) return false;
  if (!(x >= 0) || x > 1e7f) return false;
  const LicUst stare = u;
  const float stary_zb = u.zbiornik;
  switch (p) {
    case LU_PRZEL:
      if (x <= 0) return false;
      u.poprz = u.przel, u.przel = x / lic_skala(u), u.skal = 1;
      break;
    case LU_ZBIORNIK:
      u.zbiornik = x * lj_duza(u.jm);
      if (stary_zb <= 0 || l.s.zostalo > u.zbiornik) l.s.zostalo = 0;  // ile jest teraz, powie dopiero tankowanie
      break;
    case LU_CENA: u.cena = x; break;
    case LU_BOCZ: return l.ina() >= 0 && bateria.ustaw_kanal(l.ina(), bateria.urz(l.ina()), x * 1000);
    case LU_ZWLOKA:
      if (x > 5) return false;
      u.zwloka = (uint16_t) lroundf(x * 1000);
      break;
    case LU_OBR: u.imp_obr = x; break;
    case LU_GEST: u.gestosc = x; break;
    case LU_KAL: lic_x = x; return true;
    case LU_TANK: lic_x = x * lj_duza(u.jm); return true;
    default: return false;
  }
  const LicUst nowe = u;
  if (!l.napraw()) return u = stare, false;
  u = nowe;
  lic_we.zapisz(lic_nr, true);
  return true;
}
// klawisz "Zmien" przy wyborze z listy
inline void lic_par_dalej(int p) {
  Licznik &l = lic();
  LicUst &u = l.u;
  switch (p) {
    case LU_KANAL: bateria.ustaw_kanal(l.ina(), !bateria.urz(l.ina()), bateria.kan.bocz[l.ina()]); return;
    case LU_SYGNAL: u.zrodlo = l.ina() >= 0 ? LZ_INA1 + (l.ina() + 1) % 3 : (u.zrodlo + 1) % LZ_INA1; break;
    case LU_WEJSCIE: u.wejscie = (u.wejscie + 1) % 16; break;
    case LU_STAN: u.wysoki = !u.wysoki; break;
    case LU_AC: u.ac = !u.ac; break;
    case LU_FILTR: u.filtr = (u.filtr + 1) % 7; break;
    case LU_SPOSOB: u.sposob = (u.sposob + 1) % LS_INA, u.przel = 1, u.poprz = 0, u.skal = 0; break;
    case LU_JEDN: {
      u.jm = l.ina() >= 0 ? (u.jm == LJ_AH ? LJ_KWH : LJ_AH) : (u.jm + 1) % LJ_AH, u.przel = 1, u.poprz = 0, u.skal = 0, u.zbiornik = 0, u.cena = 0;
      const uint32_t od = l.s.od_ts;
      l.s = LicStan{}, l.s.od_ts = od;
      break;
    }
    case LU_WTRYSKI: u.wtryski = u.wtryski >= 12 ? 1 : u.wtryski + 1; break;
    case LU_GPS: u.gps = !u.gps; break;
    default: return;
  }
  lic_we.przelacz(lic_nr);
  lic_we.zapisz(lic_nr, true);
}
inline void buduj_licust(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  lv_obj_t *r = nullptr;
  const bool ina = lic().ina() >= 0;
  if (lic().u.zrodlo != LZ_KLAWISZ && !ina) {
    r = u_rzad(l, 32);
    lv_obj_set_size(u_przycisk(r, "Kalibracja", akcja_cb, LV_EVENT_CLICKED, A_LIC_KAL, 0x2E7D32), 149, 32);
    lv_obj_set_size(u_przycisk(r, "Sprawdz sygnal", akcja_cb, LV_EVENT_CLICKED, A_LIC_SYG), 149, 32);
  }
  for (int q = 0; q < LU_ILE; q++) {
    const int p = !ina ? q : q == 0 ? LU_KANAL : q <= LU_KANAL ? q - 1 : q;  // przy mierniku najpierw: co mierzy kanał
    if (!lic_par_jest(p)) continue;
    const bool ostroz = p == LU_JEDN && lic().s.razem > 0;
    r = u_rzad(l, 28);
    lv_obj_t *k = u_pole(r, &st_wiersz);
    lv_obj_set_size(k, 238, 28);
    lv_obj_align(u_napis(k, ostroz ? "Jednostka (zeruje!)" : lic_par_nazwa(p), F12, 0xC8D0D8), LV_ALIGN_LEFT_MID, 2, 0);
    lv_obj_align(kui.wart[p] = u_napis(k, lic_par_txt(p).c_str(), F12, 0xFFFFFF), LV_ALIGN_RIGHT_MID, -2, 0);
    lv_obj_set_size(u_przycisk(r, ostroz ? "Trzymaj" : "Zmien", akcja_cb, ostroz ? LV_EVENT_LONG_PRESSED : LV_EVENT_CLICKED, A_LIC_U0 + p, 0, F12), 60, 28);
  }
  u_przycisk_szer(l, "Zmien profil albo wylacz", LV_EVENT_CLICKED, A_LIC_PROFILE);
  if (lic().u.poprz > 0) u_przycisk_szer(l, "Poprzedni przelicznik", LV_EVENT_CLICKED, A_LIC_COFNIJ);
  if (ina) {
    u_opis(l, "Kanal mierzy: inne urzadzenie nie wplywa na procent baterii, jej nauke i usypianie tego modulu.");
    u_opis(l, (std::string(TL("Rezystor pomiarowy na plytce INA to zwykle 0.1 oma. Z tym, ktory jest ustawiony, zakres konczy sie na ok. ")) +
               esphome::str_sprintf("%.1f A.", (bateria.trzy ? 163.8f : 320) / bateria.kan.bocz[lic().ina()])).c_str());
    u_opis(l, "Gdy modul spi, licznik nie liczy.");
    return;
  }
  u_opis(l, "IO35 jest na zlaczu P3 i nie ma tam 3.3 V: rezystor ok. 10 k miedzy IO35 a 3.3 V z CN1. Na wejscie najwyzej 3.3 V, sygnal 12 / 24 V tylko przez transoptor.");
  u_opis(l, "Ekspander widzi sygnaly od ok. 40 ms. Wtrysk tylko przez IO35, IO27 albo IO22. Gdy modul spi, licznik nie liczy.");
}

// ---------------------------------------------------------------------
//  Kalibracja
// ---------------------------------------------------------------------
inline double lic_prawda() {  // wpisane, przeliczone na bazowe
  const LicUst &u = lic().u;
  return lic_waga && u.gestosc > 0 ? lic_x / u.gestosc : lic_x;
}
inline void lic_ruszaj(int n) {  // klawisze - / +: -10, -1, +1, +10
  static const int D[4] = {-10, -1, 1, 10};
  const Licznik &l = lic();
  const bool tank = kui.otwarty == E_LICTANK;
  const float krok = tank ? lj_duza(l.u.jm) : 1;
  if (!tank && lic_x <= 0) lic_x = roundf((float) l.kal_il * (lic_waga && l.u.gestosc > 0 ? l.u.gestosc : 1));
  lic_x = std::max(0.0f, lic_x + D[n & 3] * krok);
}
inline void lic_klawisze_x(lv_obj_t *k) {
  static const char *const T[4] = {"-10", "-1", "+1", "+10"};
  lv_obj_t *r = u_rzad(k, 34);
  for (int i = 0; i < 4; i++) {
    if (i == 2) {
      lv_obj_t *s = u_kafel(r, 0, 0, 98, 34, A_LIC_WPISZ);
      lv_obj_center(kui.a[3] = u_napis(s, "", &lv_font_montserrat_16, 0xFFFFFF));
    }
    lv_obj_set_size(u_przycisk(r, T[i], akcja_cb, LV_EVENT_CLICKED, A_LIC_D0 + i), 44, 34);
  }
}
inline void buduj_lickal(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  const Licznik &x = lic();
  const bool droga = x.u.jm == LJ_DROGA;
  lv_obj_t *k = u_karta(l, droga ? "1. PRZEJEDZ ZNANY ODCINEK" : x.paliwo() ? "1. PUSC PALIWO DO MIARKI" : "1. ODMIERZ ZNANA ILOSC", 0x8FD3FF);
  kui.a[0] = u_opis(k, "", 0xFFFFFF);
  u_przycisk_szer(k, x.kal_wl ? "Od nowa" : "Start", LV_EVENT_CLICKED, A_LIC_KAL_START, x.kal_wl ? 0 : 0x2E7D32);
  if (x.kal_wl) {
    k = u_karta(l, "2. ILE BYLO NAPRAWDE?", 0x8FD3FF);
    lic_klawisze_x(k);
    if (x.paliwo() && x.u.gestosc > 0) u_przycisk_szer(k, lic_waga ? "Waze w gramach" : "Mierze w ml", LV_EVENT_CLICKED, A_LIC_WAGA, 0, F12);
    #ifdef Z_GPS
    if (droga && jazda.wl()) u_przycisk_szer(k, "Wez odcinek z GPS", LV_EVENT_CLICKED, A_LIC_GPS, 0, F12);
    #endif
    kui.a[1] = u_opis(l, "", 0xC8D0D8);
    u_przycisk_szer(l, LV_SYMBOL_OK " Zapisz przelicznik", LV_EVENT_CLICKED, A_LIC_KAL_ZAPISZ, 0x2E7D32);
  }
  u_opis(l, x.ma_zbiornik() && x.paliwo() ? "Mozna tez bez miarki: tankuj do pelna i wpisuj litry w Tankowanie. Modul sam zaproponuje poprawke."
                                          : "Im wiecej odmierzysz, tym dokladniej. Najlepiej co najmniej 50 impulsow.");
}
inline double lic_gps_od = NAN;  // metry z GPS przy starcie kalibracji
inline void odswiez_lickal() {
  const Licznik &x = lic();
  u_txt(kui.a[0], x.kal_wl ? esphome::str_sprintf("Impulsy: %u\nLicznik pokazal: ", (unsigned) x.kal_imp) + lic_ile(x.u.jm, x.kal_il)
                           : std::string(TL("Nacisnij Start i dopiero wtedy wlacz urzadzenie. Na koniec je wylacz.")));
  if (!x.kal_wl) return;
  u_txt(kui.a[3], lic_x > 0 ? lic_liczba(lic_x) + (lic_waga ? " g" : std::string(" ") + LJ_MALA[x.u.jm]) : std::string("--"));
  const float n = x.kal_wynik(lic_prawda());
  LicUst y = x.u;
  y.przel = n;
  std::string t = TL("Bylo: ") + lic_przel_txt(x.u);
  t += std::isnan(n) ? std::string(TL("\nWpisz ilosc, dotykajac liczby na srodku.")) : TL("\nBedzie: ") + lic_przel_txt(y) + (x.kal_malo() ? TL("  (malo impulsow, wynik niedokladny)") : "");
  u_txt(kui.a[1], t);
}

// ---------------------------------------------------------------------
//  Sprawdzenie sygnału
// ---------------------------------------------------------------------
inline void buduj_licsyg(lv_obj_t *l) {
  lv_obj_t *k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), 34);
  lv_obj_align(kui.a[0] = u_napis(k, "", &lv_font_montserrat_16, 0xFFFFFF), LV_ALIGN_LEFT_MID, 2, 0);
  lv_obj_align(kui.a[1] = u_napis(k, "", &lv_font_montserrat_20, 0xFFFFFF), LV_ALIGN_RIGHT_MID, -4, 0);
  kui.a[2] = u_opis(l, "", 0xE0E6EC);
  kui.a[3] = u_opis(l, "", 0xFFD166);
  u_przycisk_szer(l, "Licz od nowa", LV_EVENT_CLICKED, A_LIC_SYG_ZERUJ);
}
inline void odswiez_licsyg() {
  const Licznik &x = lic();
  const LicOdczyt &o = lic_we.o[lic_nr];
  const std::string z = lic_klopot(lic_nr);
  const uint32_t n = o.imp >= lic_syg_imp ? o.imp - lic_syg_imp : o.imp;
  const float hz = o.okres && o.ost && esp_timer_get_time() - o.ost < 3000000LL + 2LL * o.okres ? 1e6f / o.okres : 0;
  const bool jest = o.akt || hz > 0;
  u_txt(kui.a[0], !z.empty() ? z : o.akt ? std::string(TL("Sygnal trwa")) : jest ? std::string(TL("Sygnal jest")) : std::string(TL("Czekam na sygnal")));
  u_kolor(kui.a[0], !z.empty() ? 0xFF6B5E : jest ? 0x5FDC7A : 0xFFD166);
  u_txt(kui.a[1], hz > 0 ? esphome::str_sprintf(hz < 10 ? "%.1f / s" : "%.0f / s", hz) : std::string());
  std::string t = std::string(TL("Wejscie: ")) + (x.u.zrodlo == LZ_EKSP ? lic_par_txt(LU_WEJSCIE) : lic_par_txt(LU_SYGNAL));
  t += esphome::str_sprintf("\nImpulsow od wejscia tutaj: %u", (unsigned) n);
  t += "\n" + (o.dlug ? esphome::str_sprintf("Ostatni impuls trwal: %.1f ms", o.dlug / 1000.0f) : std::string(TL("Ostatni impuls trwal: --")));
  t += esphome::str_sprintf("\nZa krotkie, pominiete: %u", (unsigned) o.zakl);
  if (x.u.zrodlo == LZ_EKSP) t += "\n" + wejscia.bity();
  u_txt(kui.a[2], t);
  const char *r = "";
  if (x.u.zrodlo == LZ_KLAWISZ) r = TL("Ten licznik liczy klawiszem +1.");
  else if (o.zakl > 20 && o.zakl > n) r = TL("Duzo za krotkich impulsow: w Ustaw zmniejsz Najkrotszy impuls albo sprawdz przewod i GND.");
  else if (x.u.zrodlo == LZ_EKSP && o.dlug && o.dlug < 60000) r = TL("Impulsy sa na granicy mozliwosci ekspandera. Pewniej bedzie na IO35.");
  else if (!jest) r = TL("Brak impulsow? Sprawdz GND, rezystor 10 k do 3.3 V i transoptor. Na probe zewrzyj wejscie z GND.");
  u_txt(kui.a[3], r);
}

// ---------------------------------------------------------------------
//  Tankowanie, zasyp
// ---------------------------------------------------------------------
inline void buduj_lictank(lv_obj_t *l) {
  const Licznik &x = lic();
  if (!std::isnan(x.prop)) {  // po tankowaniu do pełna
    lv_obj_t *k = u_karta(l, "POPRAWIC PRZELICZNIK?", 0x8FD3FF);
    LicUst y = x.u;
    y.przel = x.prop;
    u_opis(k, (esphome::str_sprintf(x.prop_proc > 0 ? "Wlano o %.0f%% wiecej, niz policzyl licznik." : "Wlano o %.0f%% mniej, niz policzyl licznik.", fabsf(x.prop_proc)) + TL("\nBylo: ") + lic_przel_txt(x.u) +
               TL("\nBedzie: ") + lic_przel_txt(y)).c_str(), 0xFFFFFF);
    u_przycisk_szer(l, LV_SYMBOL_OK " Popraw", LV_EVENT_CLICKED, A_LIC_POPRAW, 0x2E7D32);
    u_przycisk_szer(l, "Zostaw jak jest", LV_EVENT_CLICKED, A_LIC_ZOSTAW);
    return;
  }
  lv_obj_t *k = u_karta(l, x.paliwo() ? "ILE WLANO?" : "ILE DOSYPANO?", 0x8FD3FF);
  lic_klawisze_x(k);
  kui.a[0] = u_opis(l, "", 0xC8D0D8);
  u_przycisk_szer(l, "Do pelna", LV_EVENT_CLICKED, A_LIC_PELNA, 0x2E7D32);
  u_przycisk_szer(l, "Tylko tyle, nie do pelna", LV_EVENT_CLICKED, A_LIC_CZESC);
  u_opis(l, x.paliwo() ? "Do pelna: mozna nie wpisywac litrow. Z litrami modul porowna je z licznikiem i zaproponuje dokladniejszy przelicznik."
                       : "Dotknij liczby na srodku, zeby wpisac dokladnie.");
}
inline void odswiez_lictank() {
  const Licznik &x = lic();
  if (!kui.a[3]) return;
  u_txt(kui.a[3], lic_x > 0 ? lic_liczba(lic_x / lj_duza(x.u.jm)) + " " + lic_duza(x) : std::string("--"));
  u_txt(kui.a[0], TL("Teraz w zbiorniku: ") + lic_ile(x.u.jm, x.s.zostalo) + " / " + lic_ile(x.u.jm, x.u.zbiornik));
}

// ---------------------------------------------------------------------
//  Wykres: 31 dni, jeden słupek na dzień; dotknięcie wybiera dzień
// ---------------------------------------------------------------------
inline void licwyk_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const Licznik &x = lic();
  float hi = 0;
  for (float d : x.s.dni) hi = std::max(hi, d);
  const int x0 = a.x1 + 5, y0 = a.y1 + 18, y1 = a.y2 - 16, sz = (a.x2 - 5 - x0 + 1) / 31;
  wyk_prost(l, x0, y1 + 1, x0 + 31 * sz - 1, y1 + 1, 0x56606B);
  if (hi > 0) {
    wyk_prost(l, x0, y0, x0 + 31 * sz - 1, y0, 0x2C3642);
    wyk_napis(l, x0, a.y1 + 2, 140, LV_TEXT_ALIGN_LEFT, (TL("najwiecej ") + lic_ile(x.u.jm, hi)).c_str(), 0xC8D0D8);
  }
  for (int d = 0; d < 31; d++) {
    const int px = x0 + (30 - d) * sz;
    const int h = hi > 0 ? (int) lroundf(std::max(0.0f, x.s.dni[d]) / hi * (y1 - y0)) : 0;
    if (h > 0) wyk_prost(l, px, y1 - h, px + sz - 3, y1, d == lic_dzien ? 0xFFFFFF : 0x4FA3FF);
    else if (d == lic_dzien) wyk_prost(l, px, y1 - 1, px + sz - 3, y1, 0xFFFFFF);
  }
  wyk_napis(l, x0, y1 + 3, 90, LV_TEXT_ALIGN_LEFT, TL("30 dni temu"), 0x8A949E);
  wyk_napis(l, x0 + 31 * sz - 90, y1 + 3, 90, LV_TEXT_ALIGN_RIGHT, TL("dzis"), 0x8A949E);
}
inline void odswiez_licwyk();
inline void licwyk_dotyk(lv_event_t *e) {
  lv_indev_t *i = lv_indev_active();
  if (!i) return;
  lv_point_t p;
  lv_indev_get_point(i, &p);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  lic_dzien = std::min(30, std::max(0, 30 - (int) (p.x - a.x1 - 5) / (int) ((a.x2 - 10 - a.x1 + 1) / 31)));
  odswiez_licwyk();
}
inline const char *buduj_licwyk(lv_obj_t *l) {
  lv_obj_t *k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), 116);
  lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(k, licwyk_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_event_cb(k, licwyk_dotyk, LV_EVENT_PRESSING, nullptr);
  kui.a[1] = k;
  kui.a[0] = u_opis(l, "", 0xFFFFFF);
  kui.a[2] = u_opis(l, "", 0xC8D0D8);
  static std::string t;
  t = lic_nazwa(lic_nr) + TL(": dni");
  return t.c_str();
}
inline void odswiez_licwyk() {
  const Licznik &x = lic();
  const float w = x.s.dni[lic_dzien];
  const std::string zl = lic_zl(x.koszt(w));
  u_txt(kui.a[0], (lic_dzien == 0 ? std::string(TL("Dzis")) : lic_dzien == 1 ? std::string(TL("Wczoraj")) : esphome::str_sprintf("%d dni temu", lic_dzien)) + ": " + lic_ile(x.u.jm, w) + (zl.empty() ? "" : ",  " + zl));
  std::string t = TL("7 dni: ") + lic_ile(x.u.jm, x.z_dni(7)) + TL("     31 dni: ") + lic_ile(x.u.jm, x.z_dni(31));
  const std::string c = lic_zl(x.koszt(x.z_dni(31)));
  if (!c.empty()) t += ",  " + c;
  if (x.ina() >= 0) {
    t += TL("\nRazem ") + lic_ile(LJ_AH, x.mah_razem()) + " / " + lic_ile(LJ_KWH, x.wh_razem());
    const float sr = x.srednio_ma();
    if (x.u.jm == LJ_AH && x.u.zbiornik > 0 && sr > 0.1f) t += TL("\nBateria ") + lic_ile(LJ_AH, x.u.zbiornik) + TL(" wystarczy na ok. ") + trwa((uint32_t) (x.u.zbiornik / sr * 3600));
    else if (x.u.jm == LJ_AH) t += TL("\nWpisz pojemnosc baterii w Ustaw, a zobaczysz, na ile wystarczy.");
  }
  u_txt(kui.a[2], t + TL("\nDotknij slupka, zeby zobaczyc inny dzien."));
  if (kui.a[1]) lv_obj_invalidate(kui.a[1]);
}

// ---------------------------------------------------------------------
//  Test miernikiem (v0.86, miernik.h): od - do, wykres z etapami, zapis na kartę
// ---------------------------------------------------------------------
static const uint32_t LIC_T_SEK[7] = {60, 300, 900, 3600, 8 * 3600, 24 * 3600, 0};  // 0 = z badanego modułu
inline std::string lic_t_plik, lic_t_wiersze;  // nazwa bez końcówki i wiersze czekające na zapis
inline Proby lic_t_10s;
inline double lic_t_v = 0;
inline std::string lic_t_czas(uint32_t s) {
  char b[16];
  if (s < 3600) snprintf(b, sizeof(b), "%u:%02u", (unsigned) s / 60, (unsigned) s % 60);
  else snprintf(b, sizeof(b), "%u:%02u:%02u", (unsigned) s / 3600, (unsigned) s / 60 % 60, (unsigned) s % 60);
  return b;
}
inline std::string lic_t_nazwa(int i) {
  const MierEtap &e = test_mier.d->e[i];
  if (*e.nazwa) return e.nazwa;
  return i == 0 ? std::string(TL("poczatek")) : TL("skok z ") + lic_ma(e.skad);
}
inline void lic_t_zapis(bool wszystko) {
  if (lic_t_wiersze.empty() || (!wszystko && lic_t_wiersze.size() < 900)) return;
  if (pogoda::sd.ok()) pogoda::sd.dopisz(lic_t_plik + ".csv", lic_t_wiersze, "sekunda;prad_mA;napiecie_V;etap\n");
  lic_t_wiersze.clear();
}
inline void lic_t_etapy_csv() {  // etapy osobno, bo nazwę można poprawić po teście: wtedy plik powstaje od nowa
  if (!test_mier.jest() || lic_t_plik.empty() || !pogoda::sd.ok()) return;
  std::string t;
  for (int i = 0; i < test_mier.etapow; i++) {
    const MierEtap &e = test_mier.d->e[i];
    char b[96];
    snprintf(b, sizeof(b), "%d;%u;%u;%.1f;%.1f;%.1f;%.3f;", i + 1, (unsigned) e.od, (unsigned) e.sek, e.p.sr(), e.p.mn, e.p.mx, e.mah);
    for (char *x = b; *x; x++)
      if (*x == '.') *x = ',';
    t += b + lic_t_nazwa(i) + "\n";
  }
  remove((lic_t_plik + "-etapy.csv").c_str());
  pogoda::sd.dopisz(lic_t_plik + "-etapy.csv", t, "etap;od_s;czas_s;srednio_mA;min_mA;max_mA;mAh;nazwa\n");
}
inline void lic_t_nazwij(const std::string &t) {
  test_mier.nazwij(lic_t_etap, t);
  if (!test_mier.trwa) lic_t_etapy_csv();
}
inline void lic_t_gotowe() {
  lic_t_zapis(true);
  if (!test_mier.jest()) return;
  lic_t_etapy_csv();
  koc.log(K_OK, TL("Test miernikiem: ") + lic_t_czas(test_mier.sek + 1) + ", " + lic_ile(LJ_AH, test_mier.mah) + TL(", srednio ") + lic_ma(test_mier.p.sr()));
}
inline void lic_test_koniec() {  // restart modułu
  if (!test_mier.trwa) return;
  test_mier.stop();
  lic_t_gotowe();
}
inline void lic_test_tick(uint32_t ms, uint32_t ts) {
  TestMiernika &t = test_mier;
  if (!t.trwa) return;
  const float ma = lic_we.ma[t.licznik], v = lic_we.volt[t.licznik];
  const bool czekal = t.czeka();
  const auto z = t.tick(ms, ts, ma, v, plan_etapow.etap(ms));
  if (czekal && !t.czeka()) lv_async_call(przebuduj, nullptr);
  if (t.plan && plan_etapow.przerwany && t.trwa && !t.czeka()) {
    t.stop();
    lic_t_gotowe();
    if (kui.otwarty == E_LICTEST) lv_async_call(przebuduj, nullptr);
    return;
  }
  if (t.czeka() || z == TestMiernika::NIC) return;
  if (!std::isnan(ma) && !lic_t_plik.empty()) {  // pierwsza godzina co sekundę, potem średnia z 10 sekund
    lic_t_10s.dodaj(ma), lic_t_v += v;
    const uint32_t co = t.sek < 3600 ? 1 : 10;
    if (lic_t_10s.n >= co) {
      char b[48];
      snprintf(b, sizeof(b), "%u;%.1f;%.3f;%d\n", (unsigned) t.sek, lic_t_10s.sr(), lic_t_v / lic_t_10s.n, t.etapow);
      for (char *x = b; *x; x++)
        if (*x == '.') *x = ',';
      lic_t_wiersze += b;
      lic_t_10s = Proby(), lic_t_v = 0;
      lic_t_zapis(false);
    }
  }
  if (z == TestMiernika::KONIEC) {
    lic_t_gotowe();
    if (kui.otwarty == E_LICTEST) lv_async_call(przebuduj, nullptr);
  }
}
inline bool lic_test_start(int ktory) {
  plan_etapow.zapomnij();
  if (!test_mier.start(lic_nr, LIC_T_SEK[ktory], ktory == 6, koc.czas_ok ? (uint32_t) koc.teraz : 0)) return false;
  lic_t_etap = 0;
  lic_t_wiersze.clear();
  lic_t_10s = Proby(), lic_t_v = 0;
  char c[32];
  if (koc.czas_ok) {
    const time_t w = (time_t) koc.teraz;
    struct tm a;
    localtime_r(&w, &a);
    strftime(c, sizeof(c), "%Y%m%d-%H%M%S", &a);
  } else {
    snprintf(c, sizeof(c), "bez-daty-%u", (unsigned) (esphome::millis() / 1000));
  }
  lic_t_plik = std::string(pogoda::SD_POMIARY) + "/miernik-" + c;
  return true;
}

inline void lictest_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const TestMiernika &t = test_mier;
  if (!t.jest()) return;
  const int n = t.punktow(), y0 = a.y1 + 16, y1 = a.y2 - 15, x0 = a.x1 + 48;
  if (n < 1 || !(t.p.mx > 0)) return wyk_napis(l, a.x1 + 4, (a.y1 + a.y2) / 2 - 8, 220, LV_TEXT_ALIGN_LEFT, TL("pierwszy punkt za kilka sekund"), 0x8A949E);
  const float hi = t.p.mx * 1.05f;
  lic_podzialka(l, a, hi, y0, y1);
  auto y = [&](float x) { return y1 - (int) lroundf(std::min(1.0f, std::max(0.0f, x / hi)) * (y1 - y0)); };
  // 240 punktów na 240 pikseli; krótki test jest rozciągnięty
  const int sz = std::max(1, 240 / n);
  const MierEtap &w = t.d->e[lic_t_etap];
  for (int i = 0; i < n; i++) {
    const MierPunkt &p = t.d->p[i];
    if (std::isnan(p.sr)) continue;
    const uint32_t s = i * t.krok;
    const bool ten = t.etapow > 1 && s + t.krok > w.od && s < w.od + w.sek;
    const int x = x0 + i * sz;
    wyk_prost(l, x, y(p.mx), x + sz - 1, y(p.mn), ten ? 0x7A6A35 : 0x24507A);
    wyk_prost(l, x, y(p.sr), x + sz - 1, y(p.sr) + 1, ten ? 0xFFD166 : 0x4FA3FF);
  }
  int ost = -100;
  for (int i = 0; i < t.etapow && t.etapow > 1; i++) {  // granice etapów i ich numery
    const int x = x0 + (int) (t.d->e[i].od / t.krok) * sz;
    if (i) wyk_prost(l, x, y0 - 4, x, y1, 0x56606B);
    if (x - ost < 14) continue;
    wyk_napis(l, x + 1, a.y1 + 1, 20, LV_TEXT_ALIGN_LEFT, std::to_string(i + 1).c_str(), i == lic_t_etap ? 0xFFD166 : 0xC8D0D8);
    ost = x;
  }
  wyk_napis(l, x0, y1 + 3, 60, LV_TEXT_ALIGN_LEFT, "0:00", 0x8A949E);
  wyk_napis(l, x0 + 160, y1 + 3, 80, LV_TEXT_ALIGN_RIGHT, lic_t_czas(240 / sz * t.krok).c_str(), 0x8A949E);
}
inline void odswiez_lictest();
inline void lictest_dotyk(lv_event_t *e) {
  lv_indev_t *i = lv_indev_active();
  TestMiernika &t = test_mier;
  if (!i || !t.jest() || t.punktow() < 1) return;
  lv_point_t p;
  lv_indev_get_point(i, &p);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int n = std::min(t.punktow() - 1, std::max(0, (int) (p.x - a.x1 - 48) / std::max(1, 240 / t.punktow())));
  lic_t_etap = t.etap_w(n * t.krok + t.krok - 1);
  odswiez_lictest();
}
inline const char *buduj_lictest(lv_obj_t *l) {
  TestMiernika &t = test_mier;
  if (!t.jest()) {
    static const char *const N[6] = {"1 min", "5 min", "15 min", "1 h", "8 h", "24 h"};
    u_opis(l, "Jak dlugo mierzyc? Mozna zakonczyc wczesniej, wykres sam dobierze skale.");
    lv_obj_t *r = nullptr;
    for (int i = 0; i < 6; i++) {
      if (i % 3 == 0) r = u_rzad(l, 38);
      lv_obj_set_size(u_przycisk(r, N[i], akcja_cb, LV_EVENT_CLICKED, A_LIC_T_CZAS0 + i, 0x2E7D32), 98, 38);
    }
    u_przycisk_szer(l, "Z badanego modulu", LV_EVENT_CLICKED, A_LIC_T_CZAS0 + 6, 0x1E88E5);
    u_opis(l, "Z badanego modulu: jesli mierzysz inny modul Bociek, wlacz w nim test poboru. Poda nazwy etapow, a pomiar sam sie zacznie i skonczy.");
    u_opis(l, "Skok pradu utrzymany przez 3 sekundy zaczyna nowy etap. Z karta SD powstaja pliki miernik-... w katalogu pomiary. W czasie testu modul nie zasypia.");
    return TL("Test miernikiem");
  }
  if (t.czeka()) {
    u_opis(l, "Czekam na badany modul. Wlacz w nim: Ustawienia, Modul, Bateria albo Test poboru, Zacznij test. Oba moduly musza byc w tej samej sieci.", 0xFFFFFF);
    kui.a[4] = u_opis(l, "", 0xFFD166);
    u_przycisk_szer(l, "Anuluj", LV_EVENT_CLICKED, A_LIC_T_STOP);
    return TL("Test miernikiem");
  }
  lv_obj_t *k = kui.a[1] = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), 112);
  lv_obj_add_flag(k, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(k, lictest_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_event_cb(k, lictest_dotyk, LV_EVENT_PRESSING, nullptr);
  kui.a[0] = u_opis(l, "", 0xFFFFFF);
  kui.a[2] = u_opis(l, "", 0xFFD166);
  lv_obj_t *r = u_rzad(l, 32);
  if (t.trwa) lv_obj_set_size(u_przycisk(r, "Zakoncz (trzymaj)", akcja_cb, LV_EVENT_LONG_PRESSED, A_LIC_T_STOP, 0xB23A3A), 149, 32);
  else lv_obj_set_size(u_przycisk(r, "Nowy test (trzymaj)", akcja_cb, LV_EVENT_LONG_PRESSED, A_LIC_T_NOWY, 0x2E7D32), 149, 32);
  lv_obj_set_size(u_przycisk(r, "Nazwij etap", akcja_cb, LV_EVENT_CLICKED, A_LIC_T_NAZWA), 149, 32);
  kui.a[3] = u_opis(l, "", 0xE0E6EC);
  return t.trwa ? TL("Test trwa") : TL("Wynik testu");
}
inline void odswiez_lictest() {
  const TestMiernika &t = test_mier;
  if (!t.jest()) return;
  if (t.czeka()) return u_txt(kui.a[4], TL("Teraz ") + lic_ma(lic_we.ma[t.licznik]));
  if (!kui.a[1]) return;
  lic_t_etap = std::min(lic_t_etap, t.etapow - 1);
  std::string s = (t.trwa ? std::string(TL("Trwa ")) : std::string(TL("Trwal "))) + lic_t_czas(t.sek + 1);
  if (t.trwa && t.dlugosc) s += TL(" z ") + lic_t_czas(t.dlugosc);
  s += "   " + lic_ile(LJ_AH, t.mah) + " / " + lic_wh(t.wh);
  u_txt(kui.a[0], s + TL("\nmin ") + lic_ma(t.p.n ? t.p.mn : NAN) + TL("   srednio ") + lic_ma(t.p.sr()) + TL("   max ") + lic_ma(t.p.n ? t.p.mx : NAN));
  const MierEtap &e = t.d->e[lic_t_etap];
  u_txt(kui.a[2], std::to_string(lic_t_etap + 1) + ". " + lic_t_nazwa(lic_t_etap) + ": " + lic_ma(e.p.sr()) + "  (" + (e.p.n ? lic_ma(e.p.mn) + " - " + lic_ma(e.p.mx) : std::string("--")) + "), " + lic_ile(LJ_AH, e.mah));
  s = TL("ETAPY (dotknij wykresu, zeby wybrac)");
  for (int i = 0; i < t.etapow; i++) s += "\n" + std::to_string(i + 1) + ".  " + lic_t_czas(t.d->e[i].od) + "   " + lic_ma(t.d->e[i].p.sr()) + "   " + lic_t_nazwa(i);
  if (t.etapow == TestMiernika::ETAPOW && !t.plan) s += TL("\nWiecej etapow sie nie miesci, dalej liczy sie ostatni.");
  if (!t.trwa && !pogoda::sd.ok()) s += TL("\nBez karty SD wynik zniknie po restarcie.");
  u_txt(kui.a[3], s);
  lv_obj_invalidate(kui.a[1]);
}

// ---------------------------------------------------------------------
//  Klawisze; otworz = zmiana ekranu, tytul = komunikat w nagłówku
// ---------------------------------------------------------------------
inline void lic_akcja(int a, const std::function<void(int)> &otworz, const std::function<void(const char *)> &tytul, bool z_glownego) {
  Licznik &l = lic();
  auto od_nowa = [] { lv_async_call(przebuduj, nullptr); };
  auto odsw = [z_glownego] { z_glownego ? lic_gl_odswiez() : odswiez_podrzedna(); };
  if (a == A_LIC_DRUGI) return lic_gl_przelacz();
  if (a == A_LICZNIKI) {
    lic_glowny = lic_dom = false;
    if (kui.otwarty == E_FUNKCJA || kui.otwarty == E_MENU) lic_skad = kui.otwarty;
    return otworz(E_LICZNIKI);
  }
  if (a >= A_LIC_OTW0 && a < A_LIC_OTW0 + LICZNIKOW) {
    lic_nr = a - A_LIC_OTW0;
    lic_glowny = z_glownego;
    lic_dom = z_glownego && kui.co == V_LICZNIK;
    return otworz(lic().wl() ? E_LICZNIK : E_LICPROFIL);
  }
  if (a >= A_LIC_PROF0 && a < A_LIC_PROF0 + LP_ILE) {
    const int p = a - A_LIC_PROF0;
    if (p != l.u.profil) {
      l.ustaw_profil(p, koc.czas_ok ? (uint32_t) koc.teraz : 0);
      l.u.zrodlo = LicWejscia::wolne_zrodlo(lic_nr, l.u.zrodlo);
      if (l.ina() >= 0)  // kanał, na którym coś jest, i niezajęty przez drugi licznik
        for (int k = 0; k < 3; k++)
          if (bateria.miernik() && bateria.kv[k] > 0.5f && !(liczniki[1 - lic_nr].wl() && liczniki[1 - lic_nr].ina() == k) && (bateria.urz(k) || k != bateria.kanal || k == 2 || !(bateria.kv[k + 1] > 0.5f))) {
            l.u.zrodlo = LZ_INA1 + k;
            break;
          }
      lic_we.przelacz(lic_nr);
      lic_we.zapisz(lic_nr, true);
      koc.log(K_INFO, esphome::str_sprintf("Licznik %d: ", lic_nr + 1) + TL(LP_TXT[p]));
    }
    return otworz(p == LP_WYL ? E_LICZNIKI : E_LICUST);
  }
  if (a >= A_LIC_U0 && a < A_LIC_U0 + LU_ILE) {
    const int p = a - A_LIC_U0;
    if (p == LU_NAZWA) {
      wpis_otworz(W_CZUJNIK, KF_LICZ1 + lic_nr);
      wpis.wroc = E_LICUST;
      return otworz(E_WPIS);
    }
    if (lic_par_liczba(p)) {
      wpis_otworz(W_LICZBA, p);
      wpis.t = lic_par_wpis(p);
      wpis.wroc = E_LICUST;
      return otworz(E_WPIS);
    }
    lic_par_dalej(p);
    return od_nowa();
  }
  if (a >= A_LIC_D0 && a < A_LIC_D0 + 4) return lic_ruszaj(a - A_LIC_D0), odswiez_podrzedna();
  if (a >= A_LIC_T_CZAS0 && a < A_LIC_T_CZAS0 + 7) {
    if (test_mier.trwa) return;
    if (std::isnan(lic_we.ma[lic_nr])) return tytul(TL("Miernik INA nie odpowiada"));
    if (!lic_test_start(a - A_LIC_T_CZAS0)) return tytul(TL("Za malo pamieci"));
    return od_nowa();
  }
  switch (a) {
    case A_LIC_TEST: return otworz(E_LICTEST);
    case A_LIC_T_STOP:
      test_mier.stop();
      lic_t_gotowe();
      return od_nowa();
    case A_LIC_T_NOWY: test_mier.zamknij(), lic_t_etap = 0; return od_nowa();
    case A_LIC_T_NAZWA:
      if (!test_mier.jest()) return;
      wpis_otworz(W_LICZBA, LU_ETAP);
      wpis.t = lic_t_nazwa(lic_t_etap);
      wpis.wroc = E_LICTEST;
      return otworz(E_WPIS);
    case A_LIC_PROFILE: return otworz(E_LICPROFIL);
    case A_LIC_UST: return otworz(E_LICUST);
    case A_LIC_WYK: lic_dzien = 0; return otworz(E_LICWYK);
    case A_LIC_SYG: lic_syg_imp = lic_we.o[lic_nr].imp; return otworz(E_LICSYG);
    case A_LIC_SYG_ZERUJ: lic_syg_imp = lic_we.o[lic_nr].imp; return odswiez_podrzedna();
    case A_LIC_ZERUJ:
      l.zeruj(koc.czas_ok ? (uint32_t) koc.teraz : 0);
      tytul(TL("Wyzerowany"));
      return odsw();
    case A_LIC_PLUS: l.reczny(1); return odsw();
    case A_LIC_MINUS: l.reczny(-1); return odsw();
    case A_LIC_COFNIJ:
      l.cofnij();
      lic_we.zapisz(lic_nr, true);
      return od_nowa();
    case A_LIC_KAL: lic_x = 0; return otworz(E_LICKAL);
    case A_LIC_KAL_START:
      l.kal_start();
      lic_x = 0;
      #ifdef Z_GPS
      lic_gps_od = jazda.wl() ? jazda.p.l.razem.m : NAN;
      #endif
      return od_nowa();
    case A_LIC_WAGA: lic_waga = !lic_waga, lic_x = 0; return od_nowa();
    #ifdef Z_GPS
    case A_LIC_GPS: {
      const double m = jazda.p.l.razem.m - lic_gps_od;
      if (!(m >= 200)) return tytul(TL("Za krotki odcinek z GPS"));
      lic_x = (float) m;
      return odswiez_podrzedna();
    }
    #endif
    case A_LIC_KAL_ZAPISZ: {
      const float n = l.kal_wynik(lic_prawda());
      if (std::isnan(n)) return tytul(TL(l.kal_il > 0 ? "Wpisz ilosc" : "Nie bylo impulsow"));
      l.przelicznik(n);
      lic_we.zapisz(lic_nr, true);
      koc.log(K_OK, lic_nazwa(lic_nr) + TL(": nowy przelicznik ") + lic_przel_txt(l.u));
      return otworz(E_LICUST);
    }
    case A_LIC_WPISZ: {
      const int e = kui.otwarty;
      wpis_otworz(W_LICZBA, e == E_LICTANK ? LU_TANK : LU_KAL);
      wpis.t = lic_par_wpis(wpis.nr);
      wpis.wroc = e;
      return otworz(E_WPIS);
    }
    case A_LIC_TANK: lic_x = 0, l.prop = NAN; return otworz(E_LICTANK);
    case A_LIC_PELNA: case A_LIC_CZESC:
      if (a == A_LIC_CZESC && lic_x <= 0) return tytul(TL("Wpisz ilosc"));
      koc.log(K_OK, lic_nazwa(lic_nr) + (a == A_LIC_PELNA ? TL(": do pelna ") : TL(": dolano ")) + (lic_x > 0 ? lic_ile(l.u.jm, lic_x) : std::string()));
      l.tankuj(lic_x, a == A_LIC_PELNA);
      lic_x = 0;
      lic_we.zapisz(lic_nr, false);
      return std::isnan(l.prop) ? otworz(E_LICZNIK) : od_nowa();
    case A_LIC_POPRAW:
      l.przelicznik(l.prop);
      lic_we.zapisz(lic_nr, true);
      koc.log(K_OK, lic_nazwa(lic_nr) + TL(": nowy przelicznik ") + lic_przel_txt(l.u));
      return otworz(E_LICZNIK);
    case A_LIC_ZOSTAW: l.prop = NAN; return otworz(E_LICZNIK);
    default: return;
  }
}

// ---------------------------------------------------------------------
//  Samochód jako ekran główny (v0.87, funkcja modułu "Samochod"): prędkość z GPS, przejazd, temperatura, paliwo
// ---------------------------------------------------------------------
struct Samochod {
  static const int N = 90;       // 6 minut, punkt co 4 s
  uint8_t v[N] = {};             // km/h + 1, 0 = brak
  int i = 0;
  uint32_t ms = 0;
  lv_obj_t *wyk = nullptr, *predk = nullptr, *kier = nullptr, *max = nullptr, *stan = nullptr, *n[3] = {}, *w[3] = {}, *o[3] = {};
  uint8_t zwrot = 0;
};
inline Samochod sam;
inline bool sam_ok() {
  #ifdef Z_GPS
  return jazda.wl() && jazda.odpowiada() && jazda.p.dobry(jazda.d);
  #else
  return false;
  #endif
}
inline float sam_kmh() {
  #ifdef Z_GPS
  if (sam_ok()) return jazda.d.predk < gps::Przejazd::RUCH ? 0 : jazda.d.predk;
  #endif
  return NAN;
}
inline void sam_krok(uint32_t ms) {
  if (ms - sam.ms < 4000) return;
  sam.ms = ms;
  const float x = sam_kmh();
  sam.v[sam.i] = std::isnan(x) ? 0 : (uint8_t) std::min(254.0f, x) + 1;
  sam.i = (sam.i + 1) % Samochod::N;
}
inline int sam_licznik() {  // licznik paliwa auta albo -1
  for (int i = 0; i < LICZNIKOW; i++)
    if (liczniki[i].wl() && liczniki[i].u.profil == LP_POJAZD) return i;
  return -1;
}
inline void sam_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  int hi = 0;
  for (uint8_t x : sam.v) hi = std::max(hi, (int) x);
  const int y0 = a.y1 + 9, y1 = a.y2 - 5, x0 = a.x1 + 7;
  if (hi <= 1) return wyk_napis(l, a.x1 + 4, (a.y1 + a.y2) / 2 - 8, 180, LV_TEXT_ALIGN_CENTER, TL("predkosc, 6 minut"), 0x8A949E);
  hi = std::max(20, (hi + 9) / 10 * 10);
  for (int k = 0; k < Samochod::N; k++) {
    const int x = sam.v[(sam.i + k) % Samochod::N];
    if (!x) continue;
    const int px = x0 + k * 2, py = y1 - (x - 1) * (y1 - y0) / hi;
    wyk_prost(l, px, py, px + 1, y1, 0x24507A);
    wyk_prost(l, px, py, px + 1, py + 1, 0x4FA3FF);
  }
  wyk_napis(l, a.x1 + 5, a.y1 - 2, 60, LV_TEXT_ALIGN_LEFT, std::to_string(hi).c_str(), 0x8A949E);
}
inline void sam_buduj(lv_obj_t *s) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  auto kafel = [s](int x, int y, int w, int h, int akcja) {
    lv_obj_t *k = u_kafel(s, x, y, w, h, akcja);
    return k;
  };
  lv_obj_t *k = kafel(4, 31, 192, 80, A_GPS_K0);
  sam.predk = u_napis(k, "--", &pogoda::cyfry_48, 0xFFFFFF);
  lv_obj_align(sam.predk, LV_ALIGN_TOP_RIGHT, -72, -2);
  lv_obj_align(u_napis(k, "km/h", &lv_font_montserrat_16, 0xC8D0D8), LV_ALIGN_TOP_LEFT, 116, 24);
  sam.kier = u_napis(k, "", &lv_font_montserrat_20, 0xFFD166);
  lv_obj_align(sam.kier, LV_ALIGN_TOP_LEFT, 116, -2);
  sam.max = u_napis(k, "", F12, 0xC8D0D8);
  lv_obj_align(sam.max, LV_ALIGN_BOTTOM_LEFT, 0, 4);
  sam.wyk = kafel(4, 115, 192, 64, A_GPS_K0 + 1);
  lv_obj_add_event_cb(sam.wyk, sam_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  const int g = cz_glowny(), nr = sam_licznik();
  const int A[3] = {A_GPS_K0 + 1, cz_jest(g) ? A_SZCZ0 + g : A_CZUJNIKI, nr >= 0 ? A_LIC_OTW0 + nr : A_GPS_K0};
  for (int i = 0; i < 3; i++) {
    k = kafel(200, 31 + i * 50, 116, 48, A[i]);
    sam.n[i] = u_napis_xy(k, 0, -6, "", F12, 0x8FD3FF);
    sam.w[i] = u_napis_xy(k, 0, 7, "--", &lv_font_montserrat_16, 0xFFFFFF);
    sam.o[i] = u_napis_xy(k, 0, 25, "", F12, 0xC8D0D8);
    for (lv_obj_t *x : {sam.n[i], sam.w[i], sam.o[i]}) lv_obj_set_width(x, 106), lv_label_set_long_mode(x, LV_LABEL_LONG_CLIP);
  }
  sam.stan = u_napis_xy(s, 6, 184, "", F12, 0xC8D0D8);
  lv_obj_set_width(sam.stan, 252);
  lv_label_set_long_mode(sam.stan, LV_LABEL_LONG_CLIP);
  static const Przycisk P[4] = {{"Trasa", A_GPS_K0 + 1, 0}, {"Gdzie auto", A_GPS_K0 + 2, 0}, {"Paliwo", A_LICZNIKI, 0}, {"GPS", A_GPS_K0 + 3, 0}};
  static const int X[4] = {4, 62, 138, 200}, W[4] = {55, 73, 59, 58};
  #ifdef Z_BME
  sam.zwrot = ruch.zwrot;
  if (ruch.jest()) {  // v0.88: kompas albo żyroskop podłączony, piąty klawisz
    static const int X5[4] = {4, 53, 102, 156}, W5[4] = {46, 46, 51, 40};
    for (int i = 0; i < 5; i++) {
      lv_obj_t *b = u_przycisk(s, i == 4 ? ruch.zyro() ? "Przechyl" : "Kompas" : i == 1 ? "Auto" : P[i].t, akcja_cb, LV_EVENT_CLICKED, i == 4 ? A_RUCH : P[i].akcja, 0, F12);
      lv_obj_set_style_pad_hor(b, 0, 0);
      lv_obj_set_pos(b, i == 4 ? 199 : X5[i], 204);
      lv_obj_set_size(b, i == 4 ? 60 : W5[i], 32);
    }
    return;
  }
  #endif
  for (int i = 0; i < 4; i++) {
    lv_obj_t *b = u_przycisk(s, P[i].t, akcja_cb, LV_EVENT_CLICKED, P[i].akcja, 0, F12);
    lv_obj_set_pos(b, X[i], 204);
    lv_obj_set_size(b, W[i], 32);
  }
}
inline void sam_odswiez() {
  if (kui.jest != V_SAMOCHOD) return;
  #ifdef Z_BME
  if (sam.zwrot != ruch.zwrot) {  // kompas doszedł albo zniknął: klawisze od nowa
    sam.zwrot = ruch.zwrot;
    lv_async_call([](void *) {
      if (kui.jest != V_SAMOCHOD) return;
      usun_glowna();
      utworz_glowna();
      if (kui.po_budowie) kui.po_budowie();
      odswiez_glowna();
    }, nullptr);
    return;
  }
  #endif
  u_txt(kui.nazwa, uklad.u.nazwa);
  u_txt(kui.podnazwa, std::string(kui.wersja) + "  " + TL("samochod"));
  const float v = sam_kmh();
  u_txt(sam.predk, std::isnan(v) ? std::string("--") : esphome::str_sprintf("%.0f", v));
  std::string kier, st = TL("Ten program nie ma GPS"), naj;
  uint32_t ks = 0xC8D0D8;
  std::string w[3] = {"--", "--", "--"}, o[3];
  const char *n[3] = {TL("Przejazd"), TL("Temperatura"), TL("Dzis")};
  #ifdef Z_GPS
  const auto &d = jazda.d;
  const auto &l = jazda.p.l;
  if (v > 0 && !std::isnan(d.kurs)) kier = Jazda::strona(d.kurs);
  naj = esphome::str_sprintf("srednio %.0f, najwiecej %.0f", l.ostatni.srednia(), l.ostatni.max);
  w[0] = Jazda::km(l.ostatni.m), o[0] = Jazda::czas(l.ostatni.s);
  w[2] = Jazda::km(l.dzis.m), o[2] = std::isnan(d.wys) || !sam_ok() ? TL("razem ") + Jazda::km(l.razem.m) : TL("wysokosc ") + esphome::str_sprintf("%.0f m", d.wys);
  if (!jazda.wl()) st = TL("Nie slychac modulu GPS"), ks = 0xFFB74D;
  else if (!jazda.odpowiada()) st = TL("Modul GPS nie odpowiada"), ks = 0xFF8A80;
  else if (!sam_ok()) st = TL("Szuka satelitow, potrzebuje widoku nieba"), ks = 0xFFB74D;
  else if (jazda.jedzie() && l.ostatni.s > 7200) st = TL("Ponad 2 h jazdy, zrob przerwe"), ks = 0xFFD166;
  else st = (jazda.jedzie() ? TL("Jazda") : TL("Postoj")) + esphome::str_sprintf(", satelitow %d", d.uzyte), ks = 0x9BE38F;
  #endif
  // temperatura: główny czujnik, pod spodem drugi; w pobliżu zera ostrzeżenie o śliskiej drodze
  const int g = cz_glowny();
  if (cz_jest(g)) {
    n[1] = pogoda::NAZWY[g];
    w[1] = stopnie(kui.wt[g]);
    if (!std::isnan(kui.wh[g])) o[1] = esphome::str_sprintf("wilgotnosc %.0f%%", kui.wh[g]);
    for (int i = 0; i < pogoda::CZUJNIKI; i++)
      if (i != g && cz_jest(i)) {
        o[1] = std::string(pogoda::NAZWY[i]) + " " + stopnie(kui.wt[i]);
        break;
      }
    for (int i = 0; i < pogoda::CZUJNIKI; i++)
      if (cz_jest(i) && strncmp(pogoda::NAZWY[i], "Zew", 3) == 0 && kui.wt[i] <= 3) st = TL("Na dworze ") + stopnie(kui.wt[i]) + TL(", moze byc slisko"), ks = 0xFFD166;
  } else {
    o[1] = TL("podlacz DHT22");
  }
  #ifdef Z_BME
  if (kier.empty() && ruch.kompas() && !std::isnan(ruch.kier)) kier = strona_swiata(ruch.kier);  // na postoju GPS nie zna kierunku
  if (bme.jest() && (o[1].empty() || esphome::millis() / 5000 % 2)) o[1] = esphome::str_sprintf("%.0f hPa ", bme.o.hpa) + cis_zmiana(false);
  if (ruch.zyro() && fabsf(ruch.p.bok) > 20) st = TL("Duzy przechyl na bok") + esphome::str_sprintf(" %.0f°", fabsf(ruch.p.bok)), ks = 0xFF8A80;
  #endif
  if (const int nr = sam_licznik(); nr >= 0) {  // przepływ paliwa z licznika "Pojazd"
    const Licznik &x = liczniki[nr];
    const float sr = x.na_100(), teraz = v > 10 && x.na_s > 0 ? x.na_s * 360 / v : NAN;
    n[2] = TL("Paliwo");
    w[2] = std::isnan(teraz) && std::isnan(sr) ? lic_ile(x.u.jm, x.s.dni[0]) : esphome::str_sprintf("%.1f l/100", std::isnan(teraz) ? sr : teraz);
    o[2] = x.ma_zbiornik() && sr > 0 ? TL("zasieg ") + esphome::str_sprintf("%.0f km", std::max(0.0f, x.s.zostalo / 10 / sr)) : TL("dzis ") + lic_ile(x.u.jm, x.s.dni[0]);
  }
  u_txt(sam.kier, kier);
  u_txt(sam.max, naj);
  u_txt(sam.stan, st);
  u_kolor(sam.stan, ks);
  for (int i = 0; i < 3; i++) u_txt(sam.n[i], n[i]), u_txt(sam.w[i], w[i]), u_txt(sam.o[i], o[i]);
  lv_obj_invalidate(sam.wyk);
}
#endif
