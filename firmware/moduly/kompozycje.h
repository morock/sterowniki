#pragma once
// =====================================================================
//  Kompozycje (v0.99): dodatkowe ekrany obok głównego, przesuwane palcem w bok jak panele Home Assistanta.
//  Dołączany z ekrany.h w środku namespace kolaj. Moduł sam układa listę z tego, co widzi: czujniki, piec, wentylacja, pogoda.
//  Siatka 4 x 3 na 320x240: kafel 75x65, odstęp 4, początek x 4, y 32. W RAM jest tylko ekran, który widać.
//  kui.komp = rodzaj kompozycji (nie miejsce na liście), kui.co = skąd brać dane, więc wykresy i zapytania do modułów działają jak dotąd.
// =====================================================================
enum Komp : uint8_t { KP_GLOWNA, KP_CZUJNIKI, KP_PIEC, KP_WENT, KP_POGODA, KP_ILE };
static const int KP_KAFLI = 6, KP_MODUL = 32;  // KP_MODUL + miejsce na liście modułów
struct KompDane {
  lv_obj_t *kreski = nullptr, *pas = nullptr, *ikona = nullptr, *duze = nullptr, *opis = nullptr, *wiatr = nullptr;
  lv_obj_t *pt[REK_PUNKTOW] = {};
  uint8_t kaf[KP_KAFLI] = {};
  uint8_t ile = 0, dht = 0;  // kafle kompozycji Czujniki, w tym duże kafle DHT
  int8_t ikona_kod = -1;
};
inline KompDane kmp;

// ---- co jest do pokazania ----
inline int komp_czujniki(uint8_t *t) {
  int n = 0;
  for (int i = 0; i < pogoda::CZUJNIKI && n < KP_KAFLI; i++)
    if (cz_jest(i)) t[n++] = i;
  #ifdef Z_BME
  if (bme.jest() && n < KP_KAFLI) t[n++] = KF_CIS;
  #endif
  #ifdef Z_LICZNIK
  for (int i = 0; i < 2 && n < KP_KAFLI; i++)
    if (liczniki[i].wl()) t[n++] = KF_LICZ1 + i;
  #endif
  for (int i = 0; i < Synchro::MODULOW && n < KP_KAFLI; i++) {
    const Modul &m = sync_modul.moduly[i];
    if (sync_modul.obecny(m) && m.rola != sync_modul.rola && strstr(m.opis, "°")) t[n++] = KP_MODUL + i;
  }
  return n;
}
inline bool komp_modul(uint8_t rola) {
  for (const auto &m : sync_modul.moduly)
    if (sync_modul.obecny(m) && m.rola == rola) return true;
  return false;
}
inline bool komp_jest(int k) {
  const int g = widok_glowny();
  if (k == KP_CZUJNIKI) {  // tylko wtedy, gdy jest coś, czego nie widać na ekranie głównym
    uint8_t t[KP_KAFLI];
    const int n = komp_czujniki(t);
    int wlasnych = 0;
    for (int i = 0; i < n; i++) wlasnych += t[i] < pogoda::CZUJNIKI;
    return n > (g == V_CZUJNIKI ? wlasnych : g == V_ZEGAR ? std::min(wlasnych, 4) : 0);
  }
  if (k == KP_PIEC) return g != V_KOCIOL && komp_modul(M_KOCIOL);
  if (k == KP_WENT) return g != V_REKUPERACJA && (sync_modul.rola == M_REKUPERACJA || komp_modul(M_REKUPERACJA));
  if (k == KP_POGODA) return internet.jest();
  return true;
}
// gdzie jesteśmy: pełny widok pieca albo rekuperatora liczy się jak jego kompozycja
inline int komp_teraz() {
  if (kui.komp || kui.co == widok_glowny()) return kui.komp;
  return kui.co == V_KOCIOL ? KP_PIEC : kui.co == V_REKUPERACJA ? KP_WENT : KP_GLOWNA;
}
inline int komp_nowa = -1;
inline void komp_otworz(void *) {
  if (komp_nowa < 0 || kui.jest == V_BRAK) return;
  usun_glowna();
  kui.komp = komp_nowa;
  kui.co = kui.komp == KP_PIEC ? V_KOCIOL : kui.komp == KP_WENT ? V_REKUPERACJA : kui.komp ? V_ZEGAR : widok_glowny();
  komp_nowa = -1;
  utworz_glowna();
  if (kui.po_budowie) kui.po_budowie();
  odswiez_glowna();
}
inline void komp_przesun(int kier) {
  const int t = komp_teraz();
  int k = t;
  do k = (k + kier + KP_ILE) % KP_ILE;
  while (k != t && !komp_jest(k));
  if (k == t && k == kui.komp) return;
  komp_nowa = k;
  lv_async_call(komp_otworz, nullptr);  // po obsłudze dotyku: znika kafel, który palec właśnie trzyma
}
inline void komp_gest_cb(lv_event_t *) {
  lv_indev_t *d = lv_indev_active();
  if (!d) return;
  const lv_dir_t k = lv_indev_get_gesture_dir(d);
  if (k != LV_DIR_LEFT && k != LV_DIR_RIGHT) return;
  lv_indev_wait_release(d);  // puszczenie palca nie otworzy już kafelka
  komp_przesun(k == LV_DIR_LEFT ? 1 : -1);
}
// kreski na samym dole: ile jest ekranów i który widać
inline void komp_kreski_rysuj(lv_event_t *e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int t = komp_teraz(), h = lv_area_get_height(&a), sz = h * 5, od = h * 2;
  int n = 0;
  for (int i = 0; i < KP_ILE; i++) n += i == t || komp_jest(i);
  if (n < 2) return;
  int x = (a.x1 + a.x2 - n * (sz + od) + od) / 2;
  for (int i = 0; i < KP_ILE; i++) {
    if (i != t && !komp_jest(i)) continue;
    wyk_prost(lv_event_get_layer(e), x, a.y1, x + sz - 1, a.y2, i == t ? 0x8FD3FF : 0x56606B);
    x += sz + od;
  }
}
inline uint32_t komp_podpis() {
  uint32_t p = 0;
  for (int i = 0; i < KP_ILE; i++) p |= (uint32_t) komp_jest(i) << i;
  return p;
}
inline void komp_kreski(lv_obj_t *s) {
  static bool gest = false;
  if (!gest) lv_obj_add_event_cb(s, komp_gest_cb, LV_EVENT_GESTURE, nullptr);  // ekran z YAML żyje cały czas
  gest = true;
  lv_obj_t *o = kmp.kreski = u_pole(s, &st_pusty);
  lv_obj_set_pos(o, 60, 237);
  lv_obj_set_size(o, 200, 3);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(o, komp_kreski_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
}
inline void komp_kreski_odswiez() {
  static uint32_t byl = 0;
  const uint32_t p = komp_podpis();
  if (p != byl && kmp.kreski) lv_obj_invalidate(kmp.kreski);
  byl = p;
}

// ---- ikona pogody: słońce, chmura, deszcz, śnieg, burza (kody WMO) ----
inline void komp_kolo(lv_layer_t *l, int x, int y, int r, uint32_t kol) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = barwa(kol);
  d.radius = LV_RADIUS_CIRCLE;
  const lv_area_t a = {x - r, y - r, x + r, y + r};
  lv_draw_rect(l, &d, &a);
}
inline void komp_ikona_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int k = internet.p.kod;
  const float j = lv_area_get_width(&a) / 48.0f;  // rysunek na siatce 48 x 48
  auto X = [&](float v) { return a.x1 + (int) lroundf(v * j); };
  auto Y = [&](float v) { return a.y1 + (int) lroundf(v * j); };
  auto kreska = [&](float x1, float y1, float x2, float y2, float gr, uint32_t kol) {
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.color = barwa(kol);
    d.width = std::max(1, (int) lroundf(gr * j));
    d.round_start = d.round_end = 1;
    d.p1.x = X(x1), d.p1.y = Y(y1), d.p2.x = X(x2), d.p2.y = Y(y2);
    lv_draw_line(l, &d);
  };
  const bool slonce = k >= 0 && k <= 2, chmura = k >= 1, sama = k == 0;
  if (slonce) {
    const float sx = sama ? 24 : 31, sy = sama ? 24 : 15, r = sama ? 9 : 7;
    for (int i = 0; i < 8; i++) {
      const float c = cosf(i * 0.7854f), s = sinf(i * 0.7854f);
      kreska(sx + c * (r + 4), sy + s * (r + 4), sx + c * (r + 7), sy + s * (r + 7), 2.5f, 0xFFD166);
    }
    komp_kolo(l, X(sx), Y(sy), (int) (r * j), 0xFFD166);
  }
  if (chmura) {
    const uint32_t kol = k <= 2 ? 0xE0E6EC : 0x8A949E;
    komp_kolo(l, X(15), Y(25), (int) (7 * j), kol);
    komp_kolo(l, X(25), Y(20), (int) (9 * j), kol);
    komp_kolo(l, X(35), Y(25), (int) (7 * j), kol);
    wyk_prost(l, X(15), Y(24), X(35), Y(25) + (int) (7 * j), kol);
  }
  const bool snieg = (k >= 71 && k <= 77) || k == 85 || k == 86, burza = k >= 95;
  const bool deszcz = !snieg && !burza && k >= 51, mgla = k == 45 || k == 48;
  for (int i = 0; i < 3; i++) {
    if (deszcz) kreska(17 + i * 9, 36, 14 + i * 9, 43, 2.5f, 0x4FA3FF);
    if (snieg) komp_kolo(l, X(15 + i * 10), Y(i == 1 ? 43 : 38), std::max(1, (int) (2 * j)), 0xE0E6EC);
    if (mgla && i < 2) kreska(10, 37 + i * 6, 40, 37 + i * 6, 2.5f, 0x8A949E);
  }
  if (burza) kreska(27, 34, 21, 40, 3, 0xFFD166), kreska(21, 40, 28, 40, 3, 0xFFD166), kreska(28, 40, 22, 47, 3, 0xFFD166);
}

// ---- budowa ----
inline int kx(int kol) { return 4 + kol * 79; }
inline int ky(int rzad) { return 32 + rzad * 69; }
inline int ksz(int kolumn) { return kolumn * 79 - 4; }
inline KafUI &komp_kaf(int i) { return i < 5 ? kui.kp[i] : kui.kl[i - 5]; }
// kafel z nazwą i dopiskiem po lewej, wartością po prawej; i = numer kafla na ekranie
inline void komp_pole_xy(lv_obj_t *s, int i, int x, int y, int w, int h) {
  utworz_kafel(s, komp_kaf(i), x, y, w, h, 1 + i);
  pogoda::klawisz(lv_obj_get_parent(komp_kaf(i).n));  // każdy kafel coś otwiera, więc wystaje jak klawisz
}
inline void komp_pole(lv_obj_t *s, int i, int kol, int rzad, int kolumn) { komp_pole_xy(s, i, kx(kol), ky(rzad), ksz(kolumn), 65); }
inline void komp_wpisz(int i, const Karta &k) { odswiez_kafel(komp_kaf(i), k, 1 + i); }
inline void komp_doby(lv_obj_t *s, int rzad) {
  lv_obj_t *k = kui.doby = u_kafel(s, kx(0), ky(rzad), ksz(4), 65, A_SPALANIE);
  kui.doby_suma = 0;
  lv_obj_add_event_cb(k, doby_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
}
inline void utworz_kompozycje(lv_obj_t *s) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  kui.nl = kui.np = kui.ncz = 0;
  kui.dol = D_LINIA;
  naglowek(s, true);
  switch (kui.komp) {
    case KP_CZUJNIKI: {
      kmp.ile = komp_czujniki(kmp.kaf);
      kmp.dht = 0;
      const int rz = (kmp.ile + 1) / 2, h = rz > 2 ? 65 : rz == 2 ? 99 : 126;
      for (int i = 0; i < kmp.ile; i++) {
        const int x = kx(i % 2 * 2), y = 32 + i / 2 * (h + 4), w = ksz(i == kmp.ile - 1 && i % 2 == 0 ? 4 : 2);
        if (kmp.kaf[i] < pogoda::CZUJNIKI && i < 4) utworz_dht(s, kui.dht[kmp.dht++], x, y, w, h, 1 + i);
        else komp_pole_xy(s, i, x, y, w, h);
      }
      break;
    }
    case KP_PIEC: {
      komp_pole(s, 0, 0, 0, 2), komp_pole(s, 1, 2, 0, 2), komp_pole(s, 2, 0, 1, 4);
      kmp.pas = u_pasek(lv_obj_get_parent(kui.kp[2].n), 5);
      lv_obj_align(kmp.pas, LV_ALIGN_BOTTOM_MID, 0, 0);
      komp_doby(s, 2);
      break;
    }
    case KP_WENT: {
      komp_pole(s, 0, 0, 0, 2), komp_pole(s, 1, 2, 0, 2), komp_pole(s, 2, 0, 2, 2), komp_pole(s, 3, 2, 2, 2);
      static const uint32_t K[REK_PUNKTOW] = {0x8FD3FF, 0x8FD3FF, 0xFF9F80, 0xFF9F80};
      for (int i = 0; i < REK_PUNKTOW; i++) {
        lv_obj_t *k = u_kafel(s, kx(i), ky(1), ksz(1), 65, A_AKW0 + i);
        lv_obj_align(u_napis(k, PUNKT_TXT[i], F12, K[i]), LV_ALIGN_TOP_MID, 0, 0);
        kmp.pt[i] = u_napis(k, "--", &lv_font_montserrat_20, 0xFFFFFF);
        lv_obj_align(kmp.pt[i], LV_ALIGN_BOTTOM_MID, 0, -4);
      }
      break;
    }
    case KP_POGODA: {
      lv_obj_t *k = u_kafel(s, kx(0), ky(0), ksz(2), 134, A_PROGNOZA);
      u_napis_xy(k, 2, 0, "Na dworze", F12, 0x8FD3FF);
      kmp.ikona = u_pole(k, &st_pusty);
      lv_obj_set_pos(kmp.ikona, 92, 2);
      lv_obj_set_size(kmp.ikona, 50, 50);
      lv_obj_remove_flag(kmp.ikona, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(kmp.ikona, komp_ikona_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
      kmp.duze = u_napis_xy(k, 2, 46, "--", &pogoda::cyfry_48, 0xFFFFFF);
      kmp.opis = u_napis_xy(k, 2, 94, "", F12, 0xC8D0D8);
      kmp.wiatr = u_napis_xy(k, 2, 109, "", F12, 0xC8D0D8);
      for (int i = 0; i < 2; i++) komp_pole(s, i, 2, i, 2), komp_pole(s, 2 + i, i * 2, 2, 2);
      break;
    }
    default: break;
  }
}
inline void odswiez_kompozycje() {
  Strona s;
  std::string tytul, pod;  // nagłówek: co to za ekran, a pod spodem jego stan
  switch (kui.komp) {
    case KP_CZUJNIKI: {
      uint8_t t[KP_KAFLI];
      const int n = komp_czujniki(t);
      if (n != kmp.ile || memcmp(t, kmp.kaf, n)) {  // czujnik albo moduł przybył lub zniknął
        komp_nowa = n ? KP_CZUJNIKI : KP_GLOWNA;
        lv_async_call(komp_otworz, nullptr);
        return;
      }
      tytul = TL("Czujniki"), pod = uklad.u.nazwa;
      for (int i = 0, d = 0; i < n; i++) {
        if (t[i] < pogoda::CZUJNIKI && i < 4) {
          odswiez_dht(kui.dht[d++], t[i], 1 + i);
          continue;
        }
        Karta k;
        if (t[i] >= KP_MODUL) karta_modulu(k, t[i] - KP_MODUL), k.akcja = A_MODULY;
        else karta_kafla(k, t[i]);
        komp_wpisz(i, k);
      }
      break;
    }
    case KP_PIEC: {
      dane_kociol(s);
      Karta w = s.l[1], t = s.l[0], z;
      if (!std::isnan(kui.o.powrot) && !std::isnan(kui.o.spaliny)) w.o = TL("powrot ") + esphome::str_sprintf("%.0f°", kui.o.powrot);  // spaliny są w nagłówku
      tytul = s.nazwa;
      if (!std::isnan(kui.o.spaliny)) pod = TL("spaliny ") + esphome::str_sprintf("%.0f°", kui.o.spaliny);
      t.akcja = t.akcja == A_PODLACZ ? A_PODLACZ : A_KOMP_PELNY;
      z = {TL("Zasobnik"), s.stan, s.duze == "--" ? s.duze : s.duze + " kg", s.kd};
      z.akcja = A_ZASYP;
      komp_wpisz(0, w), komp_wpisz(1, t), komp_wpisz(2, z);
      u_kolor(kui.kp[2].o, s.ks);
      const float p = s.duze == "--" ? NAN : proc_zasobnika();
      u_bar(kmp.pas, p, kolor_zasobnika(p));
      odswiez_doby();
      break;
    }
    case KP_WENT: {
      const bool ok = sync_modul.swieze(M_REKUPERACJA);
      const RekDane &d = rek.d;
      const RekOt &o = rek.ot;
      const bool ot = ok && rek.ot_jest(esphome::millis());
      podpisz(s, M_REKUPERACJA, TL("Rekuperacja"));
      const char *opor = ot ? rek_ot_opor() : "";
      tytul = s.nazwa;
      pod = !ok ? TL("lacze...") : d.obl ? TL("OBLODZENIE!") : *opor ? TL("duzy opor!") : ot && o.stan != 255 && o.stan & 0x20 ? TL("filtr do wymiany") : harm_opis();
      Karta a, b, c, e;
      karta_kafla(b, KF_BIEG);
      b.akcja = A_KOMP_PELNY;
      if (ok && rek.co2()) {
        karta_kafla(a, KF_CO2);
        a.akcja = A_KOMP_PELNY;
      } else {
        const float h = d.p[PR_WYCIAG].h;
        a = {TL("Wilgotnosc"), TL("z domu"), ok && !std::isnan(h) ? esphome::str_sprintf("%.0f%%", h) : std::string("--")};
        a.akcja = A_AKW0 + PR_WYCIAG;
      }
      c = {TL("Odzysk"), ok ? esphome::str_sprintf("%.0f W", rek.moc()) : std::string(""), !ok || std::isnan(d.sprawnosc) ? std::string("--") : esphome::str_sprintf("%.0f%%", d.sprawnosc)};
      c.akcja = A_AKW_WYKRES;
      const int m3 = ot && o.nawiew >= 0 ? o.nawiew : rek.przeplyw();
      e = {TL("Przeplyw"), ot && o.wywiew >= 0 ? TL("wywiew ") + std::to_string(o.wywiew) : std::string("m3/h"), ok ? std::to_string(m3) : std::string("--")};
      e.akcja = ot ? A_REK_OT : A_KOMP_PELNY;
      komp_wpisz(0, a), komp_wpisz(1, b), komp_wpisz(2, c), komp_wpisz(3, e);
      for (int i = 0; i < REK_PUNKTOW; i++) {
        u_txt(kmp.pt[i], ok ? stopnie(d.p[i].t) : std::string("--"));
        u_kolor(kmp.pt[i], i == PR_WYRZUT && d.obl ? 0xFF5050 : 0xFFFFFF);
      }
      break;
    }
    case KP_POGODA: {
      const PogodaNet &p = internet.p;
      const bool jest = internet.jest();
      tytul = TL("Pogoda"), pod = uklad.u.miasto;
      u_txt(kmp.duze, jest ? esphome::str_sprintf("%.0f°", p.teraz + 0.0f) : std::string("--"));
      u_txt(kmp.opis, jest ? pogoda_opis(p.kod) : "");
      u_txt(kmp.wiatr, jest ? TL("wiatr ") + esphome::str_sprintf("%.0f km/h", p.wiatr) : std::string(""));
      if (kmp.ikona_kod != (int8_t) p.kod) lv_obj_invalidate(kmp.ikona);
      kmp.ikona_kod = p.kod;
      for (int i = 0; i < 3; i++) {
        Karta k;
        karta_pogody(k, i + 1);
        komp_wpisz(i == 2 ? 2 : i, k);
      }
      Karta k;
      #ifdef Z_BME
      if (bme.jest()) karta_cisnienia(k);
      else
      #endif
        k = {TL("Opady"), TL("dzis"), esphome::str_sprintf("%d%%", p.opad[0])}, k.akcja = A_PROGNOZA;
      komp_wpisz(3, k);
      break;
    }
    default: break;
  }
  u_txt(kui.nazwa, tytul);
  u_txt(kui.podnazwa, pod);
}
