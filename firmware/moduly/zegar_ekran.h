#pragma once
// =====================================================================
//  Ekran główny zegara z dużymi kaflami czujników (v0.95) i ikony stanu w nagłówku.
//  Dołączany z ekrany.h w środku namespace kolaj. Kafle pokazują max i min z ostatnich 24 godzin,
//  stuknięcie otwiera wykres i tabelę z godzinami oraz max / min od resetu (historia.h, Rekordy).
// =====================================================================

// ---- ikony stanu: kolor = stan, kształt = poziom, stuknięcie = ustawienia tej rzeczy ----
inline void ik_wifi_rysuj(lv_event_t *e) {  // kropka i trzy łuki; niezapalone są szare
  lv_obj_t *o = lv_event_get_target_obj(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  const int w = lv_area_get_width(&a), h = lv_area_get_height(&a), gr = std::max(2, h / 7);
  const lv_color_t pali = lv_obj_get_style_text_color(o, LV_PART_MAIN), gasi = barwa(0x3A4652);
  const int poziom = std::max(0, kui.zasieg);  // bez sieci zostaje czerwona kropka
  for (int i = 0; i < 4; i++) {
    lv_draw_arc_dsc_t d;
    lv_draw_arc_dsc_init(&d);
    d.color = i <= poziom ? pali : gasi;
    d.center.x = a.x1 + w / 2;
    d.center.y = a.y2 - gr / 2;
    d.radius = i ? (h - gr / 2) * i / 3 : gr;
    d.width = i ? gr : gr + 1;
    d.start_angle = i ? 222 : 0;
    d.end_angle = i ? 318 : 360;
    lv_draw_arc(lv_event_get_layer(e), &d);
  }
}
inline void ik_cb(lv_event_t *e) {  // 0 karta SD, 1 Home Assistant, 2 zasięg, 3 bateria
  const int n = (int) (intptr_t) lv_event_get_user_data(e);
  if (n == 2) return kui.akcja(A_SIECWYK);
  if (n == 3) return kui.akcja(A_BATERIA);
  if (n == 1) return kui.akcja(A_DZIAL0 + 2);
  kui.dzial = 4;
  for (int i = 0; i < kui.spis(); i++)
    if (kui.poz[i].naglowek() && kui.poz[i].format && !strcmp(kui.poz[i].format, "Karta SD")) return kui.akcja(A_GRUPA0 + i);
  kui.akcja(A_DZIAL0 + 4);
}
// x = lewe brzegi pól: karta, HA, zasięg, bateria (-1 = bez ikony); pola mają cały nagłówek wysokości
inline void ikony_stanu(lv_obj_t *s, const int (&x)[4], int szer, int y) {
  for (int i = 0; i < 4; i++) {
    if (x[i] < 0) continue;
    lv_obj_t *k = u_pole(s, &st_pusty);
    lv_obj_set_pos(k, x[i], 0);
    lv_obj_set_size(k, szer, 30);
    lv_obj_add_event_cb(k, ik_cb, LV_EVENT_CLICKED, (void *) (intptr_t) i);
    lv_obj_t *o;
    if (i == 2) {
      o = kui.ik_wifi = u_pole(k, &st_pusty);
      lv_obj_set_size(o, 20, 14);
      lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_set_style_text_color(o, barwa(0xFF5050), 0);
      lv_obj_add_event_cb(o, ik_wifi_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
    } else {
      o = u_napis(k, i == 0 ? LV_SYMBOL_SD_CARD : i == 1 ? LV_SYMBOL_HOME : LV_SYMBOL_BATTERY_EMPTY, &lv_font_montserrat_14, 0x56606B);
      (i == 0 ? kui.ik_sd : i == 1 ? kui.ik_ha : kui.ik_bat) = o;
    }
    lv_obj_align(o, LV_ALIGN_TOP_MID, 0, y);
  }
}
// szary = nie ma, zielony = działa, żółty = słabo, czerwony = było i znikło albo bardzo słabo
inline void odswiez_ikony(bool wifi, bool internet_jest, bool ha, int rssi) {
  static bool byla_sd = false, bylo_ha = false;
  const bool sd = pogoda::sd.ok();
  byla_sd |= sd, bylo_ha |= ha;
  u_kolor(kui.ik_sd, sd ? 0x60C060 : byla_sd ? 0xFF5050 : 0x56606B);
  u_kolor(kui.ik_ha, ha ? 0x60C060 : bylo_ha ? 0xFF5050 : 0x56606B);
  const int z = poziom_wifi(wifi, rssi);
  u_kolor(kui.ik_wifi, !wifi ? 0xFF5050 : !internet_jest || z < 1 ? 0xFFD166 : 0x60C060);
  if (kui.ik_wifi && z != kui.zasieg) lv_obj_invalidate(kui.ik_wifi);
  kui.zasieg = z;
  if (!kui.ik_bat) return;
  static const char *const B[5] = {LV_SYMBOL_BATTERY_EMPTY, LV_SYMBOL_BATTERY_1, LV_SYMBOL_BATTERY_2, LV_SYMBOL_BATTERY_3, LV_SYMBOL_BATTERY_FULL};
  const bool jest = bateria.jest() && !std::isnan(bateria.proc);
  const int p = jest ? (int) lroundf(bateria.proc) : 0;
  u_txt(kui.ik_bat, jest && bateria.laduje() ? LV_SYMBOL_CHARGE : B[poziom_baterii(p)]);
  const uint32_t kol = !jest ? 0x56606B : bateria.laduje() ? 0x60C060 : p < 15 ? 0xFF5050 : p < 35 ? 0xFFD166 : 0x60C060;
  u_kolor(kui.ik_bat, kol);
  u_txt(kui.ik_proc, jest ? std::to_string(p) + "%" : std::string(""));
  u_kolor(kui.ik_proc, kol == 0x60C060 ? 0xC8D0D8 : kol);
}

// ---- ekran główny ----
static const int DHT_KAFLI = 4;
// max / min jednego czujnika z 24 godzin: 0 = max temp., 1 = min temp., 2 = max wilg., 3 = min wilg.
inline std::string dht_mm(const pogoda::Wynik &w, int i) {
  if (!(i < 2 ? w.t_ok : w.h_ok)) return "";
  const float v = i == 0 ? w.tmax : i == 1 ? w.tmin : i == 2 ? w.hmax : w.hmin;
  return std::string(i % 2 ? LV_SYMBOL_DOWN " " : LV_SYMBOL_UP " ") + esphome::str_sprintf(i < 2 ? "%.1f°" : "%.0f%%", v);
}
inline void utworz_dht(lv_obj_t *s, KafDht &k, int x, int y, int w, int h, int nr) {
  const lv_font_t *F12 = &lv_font_montserrat_12, *F14 = &lv_font_montserrat_14;
  static const uint32_t KOL[4] = {0xFF9F80, 0x80C8FF, 0xFF9F80, 0x80C8FF};
  lv_obj_t *o = u_pole(s, &st_karta);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, barwa(0x2C3846), LV_STATE_PRESSED);
  lv_obj_add_event_cb(o, akcja_nr_cb, LV_EVENT_CLICKED, (void *) (intptr_t) nr);
  pogoda::klawisz(o);
  const bool maly = h < 100, szeroki = !maly && w > 200;
  k.szeroki = szeroki;
  k.n = u_napis_xy(o, 2, maly ? -2 : 0, "", maly ? F12 : F14, 0x8FD3FF);
  lv_obj_set_width(k.n, maly ? 92 : w - 14);
  lv_label_set_long_mode(k.n, LV_LABEL_LONG_CLIP);
  k.t = u_napis_xy(o, 0, maly ? 18 : szeroki ? 20 : 15, "--", maly ? &pogoda::cyfry_28 : &pogoda::cyfry_48, 0xFFFFFF);
  k.h = u_napis_xy(o, szeroki ? 164 : 0, szeroki ? 20 : 89, "", maly ? F14 : szeroki ? &pogoda::cyfry_48 : &pogoda::cyfry_28, 0xB4E2FF);
  if (maly) lv_obj_align(k.h, LV_ALIGN_TOP_RIGHT, 0, -3);
  if (!maly && !szeroki) {  // kreska między temperaturą a wilgotnością
    lv_obj_t *l = k.kreska = u_pole(o, &st_pusty);
    lv_obj_set_pos(l, 0, 84);
    lv_obj_set_size(l, w - 10, 1);
    lv_obj_set_style_bg_color(l, barwa(0x2C3642), 0);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  }
  static const int16_t M[3][4][2] = {{{2, 67}, {74, 67}, {86, 88}, {86, 102}}, {{2, 76}, {2, 96}, {166, 76}, {166, 96}}, {{88, 18}, {88, 34}, {0, 0}, {0, 0}}};
  for (int i = 0; i < (maly ? 2 : 4); i++) {
    const int16_t *m = M[maly ? 2 : szeroki][i];
    k.mm[i] = u_napis_xy(o, m[0], m[1], "", szeroki ? F14 : F12, KOL[i]);
  }
}
inline void odswiez_dht(KafDht &k, int cz, int nr) {
  kui.akc[nr] = A_SZCZ0 + cz;
  const auto w = cz_doba(cz);
  const bool wilg = !std::isnan(kui.wh[cz]);
  u_txt(k.n, pogoda::NAZWY[cz]);
  u_txt(k.t, stopnie(kui.wt[cz]));
  u_txt(k.h, wilg ? esphome::str_sprintf("%.0f%%", kui.wh[cz]) : std::string(""));
  for (int i = 0; i < 4; i++) {
    if (!k.mm[i]) continue;
    std::string t = i < 2 || wilg ? dht_mm(w, i) : std::string("");
    if (k.szeroki && !t.empty()) t += "   " + godz_txt(i == 0 ? w.kiedy_tmax : i == 1 ? w.kiedy_tmin : i == 2 ? w.kiedy_hmax : w.kiedy_hmin);
    u_txt(k.mm[i], t);
  }
  if (k.kreska) lv_obj_set_style_bg_opa(k.kreska, wilg ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
}
inline void utworz_zegar(lv_obj_t *s, const Strona &d) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  kui.nl = d.nl, kui.np = d.np, kui.dol = d.dol, kui.ncz = d.ncz;
  lv_obj_t *k = u_pole(s, &st_pusty);
  lv_obj_set_pos(k, 0, 0);
  lv_obj_set_size(k, 138, 52);
  lv_obj_add_event_cb(k, akcja_nr_cb, LV_EVENT_CLICKED, (void *) (intptr_t) 0);
  kui.duze = u_napis_xy(k, 6, 1, "--:--", &pogoda::cyfry_48, 0xFFFFFF);
  kui.data_dz = u_napis_xy(s, 140, 5, "", F12, 0xFFFFFF);
  kui.stan = u_napis_xy(s, 140, 20, "", F12, 0x8FD3FF);
  kui.nazwa = u_napis_xy(s, 140, 35, "", F12, 0x8A949E);
  lv_obj_set_width(kui.nazwa, 118);
  lv_label_set_long_mode(kui.nazwa, LV_LABEL_LONG_CLIP);
  kui.osoba = u_napis_xy(s, 260, 35, "", F12, 0xFFD166);
  lv_obj_set_width(kui.osoba, 56);
  lv_label_set_long_mode(kui.osoba, LV_LABEL_LONG_CLIP);
  lv_obj_set_style_text_align(kui.osoba, LV_TEXT_ALIGN_RIGHT, 0);
  if (bateria.wl) {
    ikony_stanu(s, {216, 241, 266, 293}, 26, 5);
    kui.ik_proc = u_napis_xy(s, 284, 20, "", F12, 0xC8D0D8);
    lv_obj_set_width(kui.ik_proc, 32);
    lv_obj_set_style_text_align(kui.ik_proc, LV_TEXT_ALIGN_RIGHT, 0);
  } else {
    ikony_stanu(s, {238, 265, 292, -1}, 28, 5);
  }
  for (int i = 0; i < d.ncz; i++) {
    const bool caly = d.ncz == 1 || (d.ncz == 3 && i == 2), pol = d.ncz > 2;
    utworz_dht(s, kui.dht[i], caly || i % 2 == 0 ? 4 : 162, 54 + (pol ? i / 2 * 65 : 0), caly ? 312 : 154, pol ? 61 : 126, 3 + i);
  }
  k = u_kafel(s, 4, 184, 254, 52, A_NIC);
  lv_obj_remove_event_cb(k, akcja_cb);
  lv_obj_add_event_cb(k, akcja_nr_cb, LV_EVENT_CLICKED, (void *) (intptr_t) 8);
  kui.tekst = u_napis_xy(k, 0, -3, "", F12, 0xC8D0D8);  // alarm, ubranie albo inne moduły zamiast pogody
  lv_obj_set_width(kui.tekst, 244);
  lv_label_set_long_mode(kui.tekst, LV_LABEL_LONG_CLIP);
  kui.pog[0] = u_napis_xy(k, 2, -2, "", &lv_font_montserrat_20, 0xFFFFFF);
  kui.pog[1] = u_napis_xy(k, 50, 3, "", F12, 0xC8D0D8);
  kui.pog[2] = u_napis_xy(k, 2, 25, "", F12, 0x8FD3FF);
  lv_obj_set_width(kui.pog[1], d.nl ? 108 : 194);
  lv_label_set_long_mode(kui.pog[1], LV_LABEL_LONG_CLIP);
  if (d.nl) {  // budzik tylko wtedy, gdy jest ustawiony
    lv_obj_t *b = u_pole(k, &st_pusty);
    lv_obj_set_pos(b, 160, -5);
    lv_obj_set_size(b, 89, 52);
    lv_obj_add_event_cb(b, akcja_cb, LV_EVENT_CLICKED, (void *) (intptr_t) A_BUDZIKI);
    kui.bud[0] = u_napis(b, "", &lv_font_montserrat_16, 0xFFD166);
    lv_obj_align(kui.bud[0], LV_ALIGN_TOP_RIGHT, -2, 5);
    kui.bud[1] = u_napis(b, "", F12, 0xC8D0D8);
    lv_obj_align(kui.bud[1], LV_ALIGN_TOP_RIGHT, -2, 30);
  }
  u_zebatka(s);
}
inline void odswiez_zegar(const Strona &d) {
  kui.akc[0] = d.ad;
  kui.akc[8] = d.adol;
  u_txt(kui.duze, d.duze);
  u_txt(kui.data_dz, d.tryb);
  u_txt(kui.stan, d.stan);
  const std::string nw = d.nazwa + "  " + kui.wersja;  // wersja tylko, gdy się mieści
  u_txt(kui.nazwa, szer_tekstu(&lv_font_montserrat_12, nw) > 118 ? d.nazwa : nw);
  for (int i = 0; i < d.ncz; i++) odswiez_dht(kui.dht[i], d.cz[i], 3 + i);
  u_txt(kui.tekst, d.tekst);
  u_kolor(kui.tekst, d.kt);
  const bool pogoda_jest = d.tekst.empty() && internet.jest();
  const PogodaNet &p = internet.p;
  u_txt(kui.pog[0], pogoda_jest ? esphome::str_sprintf("%.0f°", p.teraz + 0.0f) : std::string(""));
  std::string opis, dalej;
  if (pogoda_jest) {
    opis = pogoda_opis(p.kod);
    if (!std::isnan(p.min[1])) dalej = std::string(TL("Jutro")) + esphome::str_sprintf(" %.0f / %.0f°", p.min[1], p.max[1]);
  }
  #ifdef Z_BME
  if (d.tekst.empty() && bme.jest()) dalej += (dalej.empty() ? "" : "   ") + esphome::str_sprintf("%.0f hPa", bme.o.hpa);
  #endif
  u_txt(kui.pog[1], opis);
  u_txt(kui.pog[2], dalej);
  if (kui.bud[0] && d.nl) {
    u_txt(kui.bud[0], LV_SYMBOL_BELL " " + d.l[0].w);
    u_txt(kui.bud[1], d.l[0].o);
  }
}
