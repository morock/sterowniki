#pragma once
// =====================================================================
//  Ekrany v0.83: układ i nazwy kafelków obok zegara (kafelki.h) oraz praca czujników (praca_czujnikow.h)
//  Wejście: Ustawienia -> Modul. Dołączany z ekrany.h, tylko tam, gdzie jest Z_REK_OT.
// =====================================================================
#ifdef Z_REK_OT

// ---------------------------------------------------------------------
//  Układ kafelków
// ---------------------------------------------------------------------
inline int kaf_wybrany = 0;  // którego nazwę zmieniamy
inline void kafle_zacznij() {
  uint8_t t[Kafle::MIEJSC];
  const int n = kafle_teraz(t);
  kafle.zacznij(t, n);
}
inline void kafle_zmienione() {
  uklad.u.prawa = Z_AUTO;  // "Obok" w Budzikach mogło pokazywać coś innego
  uklad.zmien();
  kafle.zapisz();
}
inline void buduj_kafle(lv_obj_t *l) {
  uint8_t t[KF_ILE];
  int n = 0, auto_n = 0;
  if (kafle.wlasny()) {
    for (int m = 0; m < kafle.z.ile; m++) t[n++] = kafle.nr(m);
  } else {  // układ sam: najpierw to, co widać
    auto_n = n = kafle_teraz(t);
    for (int k = 0; k < KF_ILE; k++)
      if (std::find(t, t + auto_n, k) == t + auto_n) t[n++] = k;
  }
  const lv_font_t *F12 = &lv_font_montserrat_12;
  for (int i = 0; i < n; i++) {
    const int k = t[i];
    if (!kafel_na_liscie(k)) continue;
    const bool widac = kafle.wlasny() ? kafle.widac(kafle.gdzie(k)) : i < auto_n;
    lv_obj_t *r = u_rzad(l, 30);
    lv_obj_t *o = u_kafel(r, 0, 0, 166, 30, A_KAF_N0 + k);
    lv_obj_t *a = u_napis(o, kafel_nazwa(k).c_str(), &lv_font_montserrat_14, widac ? 0xFFFFFF : 0x8A949E);
    lv_obj_align(a, LV_ALIGN_LEFT_MID, 0, 0);
    kui.wart[k] = u_napis(o, "", F12, 0xC8D0D8);
    lv_obj_align(kui.wart[k], LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_size(u_przycisk(r, LV_SYMBOL_UP, akcja_cb, LV_EVENT_CLICKED, A_KAF_G0 + k), 38, 30);
    lv_obj_set_size(u_przycisk(r, LV_SYMBOL_DOWN, akcja_cb, LV_EVENT_CLICKED, A_KAF_D0 + k), 38, 30);
    lv_obj_set_size(u_przycisk(r, widac ? "TAK" : "NIE", akcja_cb, LV_EVENT_CLICKED, A_KAF_W0 + k, widac ? 0x1E88E5 : 0, F12), 44, 30);
  }
  u_opis(l, "Dotknij nazwy, zeby ja zmienic. TAK = widac obok zegara, najwyzej 4. Ukryty czujnik dalej mierzy.");
  u_przycisk_szer(l, "Automatycznie", LV_EVENT_CLICKED, A_KAF_AUTO, kafle.wlasny() ? 0 : 0x1E88E5);
}
inline void odswiez_kafle() {
  for (int k = 0; k < KF_ILE; k++) {
    if (!kui.wart[k]) continue;
    Karta x;
    karta_kafla(x, k);
    u_txt(kui.wart[k], x.w);
  }
}

// ---------------------------------------------------------------------
//  Nazwa kafelka
// ---------------------------------------------------------------------
static const char *const KAF_GOTOWE[6] = {"Salon", "Kuchnia", "Sypialnia", "Lazienka", "Piwnica", "Na dworze"};
inline std::string czujnik_rodzaj(int i) {
  #ifdef Z_BME
  if (i == KF_CIS || i == bme.miejsce()) return bme.uklad();
  #endif
  return i < pogoda::DS_PIERWSZY ? "DHT22" : "DS18B20";
}
inline void kafel_nazwij(int k, const std::string &t) {
  if (k < pogoda::CZUJNIKI) {
    Uklad::ustaw(uklad.u.cz[k], sizeof(uklad.u.cz[0]), t);
    uklad.nazwy_czujnikow();
    uklad.zmien();
  } else {
    kafle.nazwij(k, t);
    kafle.zapisz();
  }
}
inline const char *buduj_kafnazwa(lv_obj_t *l) {
  const int k = kaf_wybrany;
  const std::string n = kafel_nazwa(k);
  lv_obj_t *c = u_karta(l, "Nazwa kafelka", 0xFFD166);
  u_napis(c, n.c_str(), &lv_font_montserrat_20, 0xFFFFFF);
  lv_obj_t *r = u_rzad(l, 34);
  lv_obj_set_size(u_przycisk(r, "Zmien nazwe", akcja_cb, LV_EVENT_CLICKED, A_KAFN_WPISZ, 0x2E7D32), 149, 34);
  lv_obj_set_size(u_przycisk(r, "Nazwa domyslna", akcja_cb, LV_EVENT_CLICKED, A_KAFN_DOM), 149, 34);
  if (k >= pogoda::CZUJNIKI) {
    u_opis(l, "Zmienia sie tylko podpis kafelka.");
    return TL("Nazwa kafelka");
  }
  u_napis(l, "Gotowe nazwy:", &lv_font_montserrat_12, 0xC8D0D8);
  Przycisk p[6];
  for (int i = 0; i < 6; i++) p[i] = {KAF_GOTOWE[i], A_KAFN_GOT0 + i, n == TL(KAF_GOTOWE[i]) ? 0x1E88E5u : 0u};
  u_menu(l, p, 6, 32);
  u_opis(l, "Pin i czujnik zostaja te same, zmienia sie tylko podpis.");
  static std::string t;
  const bool ma_pin = k != kaf_bme();
  t = TL("Czujnik: ") + czujnik_rodzaj(k);
  if (ma_pin) t += esphome::str_sprintf(" na IO%d", pogoda::czujniki.io(k < pogoda::DS_PIERWSZY ? k : pogoda::czujniki.ds_pin(k - pogoda::DS_PIERWSZY)));
  return t.c_str();
}

// ---------------------------------------------------------------------
//  Praca czujników: lista i jeden czujnik
// ---------------------------------------------------------------------
inline int praca_wybrany = 0, praca_wierszy = 0;
inline const char *praca_slowo(const PracaWynik &w) {
  return w.milczy ? "milczy" : w.skoki >= 2 ? "skoki" : w.przerwy >= 2 || w.najdl >= 300 || (w.proc >= 0 && w.proc < 90) ? "przerwy" : w.stoi ? "stoi" : "OK";
}
inline uint32_t praca_kolor(PracaCzujnikow::Ocena o) { return o == praca.MILCZY_OD ? 0xFF6B5E : o == praca.SPRAWDZ ? 0xFFD166 : 0x5FDC7A; }
inline std::string praca_godz(uint32_t temu) { return koc.czas_ok ? godz_txt(koc.teraz - temu) : trwa(temu) + TL(" temu"); }
inline std::string praca_brak(const PracaWynik &w) { return w.byl ? TL("brak od ") + praca_godz(w.bez) : std::string(TL("brak od startu modulu")); }
// podpis pod klawiszem w Ustawienia -> Modul
inline std::string praca_podpis() {
  int n, s, m;
  praca.razem(n, s, m);
  if (!n) return TL("brak czujnikow");
  if (m) return esphome::str_sprintf("%d milczy", m) + (s ? esphome::str_sprintf(", %d sprawdz", s) : std::string(""));
  return s ? esphome::str_sprintf("%d do sprawdzenia", s) : std::string(TL("wszystko dobrze"));
}
inline void buduj_prace(lv_obj_t *l) {
  kui.a[0] = u_opis(l, "", 0xFFD166);
  int n = 0;
  for (int i = 0; i < PracaCzujnikow::N; i++) {
    if (!praca.jest(i)) continue;
    n++;
    lv_obj_t *k = u_kafel(l, 0, 0, 100, 36, A_PRACA0 + i);
    lv_obj_set_width(k, lv_pct(100));
    lv_obj_t *o = kui.wart[i * 3] = u_pole(k, &st_pusty);
    lv_obj_set_size(o, 10, 10);
    lv_obj_set_style_radius(o, 5, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(o, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_t *a = u_napis(k, (kafel_nazwa(i) + " (" + czujnik_rodzaj(i) + ")").c_str(), &lv_font_montserrat_12, 0xFFFFFF);
    lv_obj_align(a, LV_ALIGN_LEFT_MID, 18, -8);
    kui.wart[i * 3 + 1] = u_napis(k, "", &lv_font_montserrat_12, 0xC8D0D8);
    lv_obj_align(kui.wart[i * 3 + 1], LV_ALIGN_LEFT_MID, 18, 7);
    lv_obj_set_width(kui.wart[i * 3 + 1], 212);
    lv_label_set_long_mode(kui.wart[i * 3 + 1], LV_LABEL_LONG_CLIP);
    kui.wart[i * 3 + 2] = u_napis(k, "", &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_align(kui.wart[i * 3 + 2], LV_ALIGN_RIGHT_MID, -4, 0);
  }
  praca_wierszy = n;
  if (!n) return (void) u_opis(l, "Raport pojawi sie po pierwszym odczycie czujnika.");
  u_przycisk_szer(l, "Licz od nowa", LV_EVENT_CLICKED, A_PRACA_ZERUJ);
}
inline void odswiez_prace() {
  int n, s, m;
  praca.razem(n, s, m);
  if (n != praca_wierszy) {  // czujnik się odezwał albo zniknął z listy
    praca_wierszy = n;
    lv_async_call(przebuduj, nullptr);
    return;
  }
  const std::string ile = praca.trwa() >= PracaCzujnikow::DOBA ? std::string(TL("Ostatnie 24 godziny")) : TL("Mierze od ") + trwa(praca.trwa());
  u_txt(kui.a[0], ile + ": " + (n ? praca_podpis() : std::string(TL("brak czujnikow"))));
  u_kolor(kui.a[0], m || s ? 0xFFD166 : 0xC8D0D8);
  for (int i = 0; i < PracaCzujnikow::N; i++) {
    if (!kui.wart[i * 3]) continue;
    const PracaWynik w = praca.wynik(i);
    std::string t = w.milczy ? praca_brak(w) : w.proc < 0 ? std::string(TL("jeszcze licze")) : esphome::str_sprintf("odczyty %d%%", w.proc);
    if (!w.milczy && w.przerwy) t += esphome::str_sprintf(", przerwy: %d", w.przerwy);
    if (!w.milczy && w.skoki) t += esphome::str_sprintf(", skoki: %d", w.skoki);
    if (w.stoi) t = TL("bez zmian przez ") + trwa(w.bez_zmian);
    const uint32_t kol = praca_kolor(praca.ocena(w));
    lv_obj_set_style_bg_color(kui.wart[i * 3], barwa(kol), 0);
    u_txt(kui.wart[i * 3 + 1], t);
    u_txt(kui.wart[i * 3 + 2], praca_slowo(w));
    u_kolor(kui.wart[i * 3 + 2], kol);
  }
}
inline void praca_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int i = praca_wybrany, N = PracaCzujnikow::P;
  const int x0 = a.x1 + 6, y0 = a.y1 + 5, y1 = a.y2 - 5;
  const float sx = (a.x2 - 6 - x0 + 1) / (float) N;
  float lo = 1e9f, hi = -1e9f;
  for (int k = 0; k < N; k++) {
    const float v = praca.punkt(i, k);
    if (!std::isnan(v)) lo = std::min(lo, v), hi = std::max(hi, v);
    const uint32_t tlo = praca.dziura(i, k) ? 0x7A2E26 : praca.stal(i, k) ? 0x6B5716 : 0;
    if (tlo) wyk_prost(l, x0 + (int) (k * sx), y0, x0 + (int) ((k + 1) * sx) - 1, y1, tlo);
  }
  wyk_prost(l, x0, y1, a.x2 - 6, y1, 0x56606B);
  if (lo > hi) return;
  const float zapas = std::max(0.3f, (1 - (hi - lo)) / 2);
  lo -= zapas, hi += zapas;
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.width = 2;
  d.color = barwa(0x8FD3FF);
  bool byl = false;
  for (int k = 0; k < N; k++) {
    const float v = praca.punkt(i, k);
    if (!std::isnan(v)) {
      d.p2.x = x0 + (int) ((k + 0.5f) * sx);
      d.p2.y = y1 - (int) lroundf((v - lo) * (y1 - y0) / (hi - lo));
      if (byl) lv_draw_line(l, &d);
      d.p1 = d.p2;
    }
    byl = !std::isnan(v);
  }
}
inline const char *buduj_prace1(lv_obj_t *l) {
  lv_obj_t *k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), 56);
  lv_obj_add_event_cb(k, praca_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  kui.a[1] = k;
  u_opis(l, "Doba. Czerwone = brak odczytu, zolte = stoi");
  kui.a[0] = u_opis(l, "", 0xFFFFFF);
  kui.a[2] = u_opis(l, "", 0xFFD166);
  static std::string t;
  t = kafel_nazwa(praca_wybrany) + " (" + czujnik_rodzaj(praca_wybrany) + ")";
  return t.c_str();
}
inline void odswiez_prace1() {
  const int i = praca_wybrany;
  const PracaWynik w = praca.wynik(i);
  const char *jm = i == PracaCzujnikow::CIS ? " hPa" : "°";
  std::string t = w.proc < 0 ? std::string(TL("Odczyty: jeszcze licze")) : esphome::str_sprintf("Odczyty: %d%%", w.proc);
  t += "\n" + (w.przerwy ? esphome::str_sprintf("Przerwy: %d, najdluzsza ", w.przerwy) + (w.najdl < 60 ? std::string("1 min") : trwa(w.najdl)) : std::string(TL("Przerwy: nie bylo")));
  t += "\n" + (w.skoki ? esphome::str_sprintf("Dziwne skoki: %d, najwiekszy %.1f", w.skoki, w.skok) + jm : std::string(TL("Dziwne skoki: nie bylo")));
  if (w.milczy) t += "\n" + praca_brak(w);
  else if (w.byl) t += "\n" + (w.bez_zmian >= 3600 ? TL("Bez zmian: od ") + praca_godz(w.bez_zmian) : std::string(TL("Wartosc zmienia sie na biezaco")));
  u_txt(kui.a[0], t);
  const auto o = praca.ocena(w);
  const bool drut = w.skoki >= 2 || w.przerwy >= 2 || w.najdl >= 300 || (w.proc >= 0 && w.proc < 90);
  u_txt(kui.a[2], w.milczy ? TL("Wniosek: czujnik nie odpowiada. Sprawdz wtyczke, zasilanie 3.3 V i przewod.")
                  : drut   ? TL("Wniosek: przerwy i skoki to najczesciej luzny przewod albo za dlugi kabel.")
                  : w.stoi ? TL("Wniosek: dawno nie bylo zadnej zmiany. Ogrzej czujnik dlonia; jesli nic nie drgnie, zawiesil sie.")
                  : w.proc < 0 ? TL("Za malo danych, zajrzyj pozniej.") : TL("Wniosek: czujnik pracuje dobrze."));
  u_kolor(kui.a[2], praca_kolor(o));
  if (kui.a[1]) lv_obj_invalidate(kui.a[1]);
}

// klawisze w Ustawienia -> Modul
inline void kafle_klawisze(lv_obj_t *l) {
  lv_obj_t *r = u_rzad(l, 42);
  uint8_t t[Kafle::MIEJSC];
  const int n = kafle.wlasny() ? kafle.widocznych() : kafle_teraz(t);
  u_przycisk_kolor(u_kafel_opis(r, 149, 42, TL("Uklad kafelkow"), kafle.wlasny() ? esphome::str_sprintf("widoczne: %d", n) : std::string(TL("automatyczny")), A_KAFLE, false), 0x37474F);
  int c, s, m;
  praca.razem(c, s, m);
  lv_obj_t *k = u_kafel_opis(r, 149, 42, TL("Praca czujnikow"), praca_podpis(), A_PRACA, false);
  u_przycisk_kolor(k, 0x37474F);
  if (m || s) lv_obj_set_style_text_color(lv_obj_get_child(k, 1), barwa(0xFFD166), 0);
  int e = 0;
  for (int i = 1; i < KP_ILE; i++) e += komp_jest(i);
  u_przycisk_kolor(u_kafel_opis(u_rzad(l, 42), 302, 42, TL("Ekrany przesuwane palcem"), TL("widoczne: ") + std::to_string(e), A_EKRANY, false), 0x37474F);
}
#endif
