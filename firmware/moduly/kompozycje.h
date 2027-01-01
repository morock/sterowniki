#pragma once
// =====================================================================
//  Kompozycje (v0.99): dodatkowe ekrany obok głównego, przesuwane palcem w bok jak panele Home Assistanta.
//  Dołączany z ekrany.h w środku namespace kolaj. Moduł sam układa listę z tego, co widzi: czujniki, piec, wentylacja, pogoda.
//  Siatka 4 x 3 na 320x240: kafel 75x65, odstęp 4, początek x 4, y 32. W RAM jest tylko ekran, który widać.
//  kui.komp = rodzaj kompozycji (nie miejsce na liście), kui.co = skąd brać dane, więc wykresy i zapytania do modułów działają jak dotąd.
// =====================================================================
enum Komp : uint8_t { KP_GLOWNA, KP_CZUJNIKI, KP_PIEC, KP_WENT, KP_POGODA, KP_MOJ, KP_ILE };
static const char *const KP_TXT[KP_ILE] = {"", "Czujniki", "Piec", "Wentylacja", "Pogoda", "Moj ekran"};
struct KompUI {  // elementy jednego kafelka; który rysunek, zależy od rodzaju i rozmiaru
  enum : uint8_t { MALY, ZWYKLY, DUZY, DHT, POGODA, WYKRES } rys;
  union {
    KafUI k;
    KafDht d;
  };
  lv_obj_t *pas;
};
struct KompDane {
  lv_obj_t *kreski = nullptr, *ikona = nullptr;
  KompUI *ui = nullptr;  // tylko na tyle kafelków, ile widać
  int8_t ikona_kod = -1;
};
inline KompDane kmp;
inline KompEkran komp_e;    // układ ekranu, który widać albo jest edytowany
inline int komp_e_nr = -1;  // której kompozycji jest komp_e
inline bool komp_ed = false;  // trwa edycja (kompozycje_edycja.h)

// ---- zapis: blob na każdy własny układ i jeden z ustawieniami wszystkich ----
enum KompTryb : uint8_t { KT_AUTO, KT_UKRYTY, KT_WLASNY };
struct KompUst {
  uint8_t wersja = 1, tryb[KP_ILE] = {}, znane = 0;  // znane: o których ekranach była już propozycja
};
inline KompUst komp_u;
inline bool komp_nvs(nvs_open_mode_t t, const std::function<void(nvs_handle_t)> &f) {
  nvs_handle_t h;
  if (pogoda::pamiec.otworz("kolaj_ekr", t, &h) != ESP_OK) return false;
  f(h);
  if (t == NVS_READWRITE) nvs_commit(h);
  nvs_close(h);
  return true;
}
inline std::string komp_klucz(int k) { return "ekran" + std::to_string(k); }
inline void komp_wczytaj() {
  komp_nvs(NVS_READONLY, [](nvs_handle_t h) {
    KompUst x;
    size_t r = sizeof(x);
    if (nvs_get_blob(h, "ekrany", &x, &r) != ESP_OK || r != sizeof(x) || x.wersja != 1) return;
    for (auto &t : x.tryb)
      if (t > KT_WLASNY) t = KT_AUTO;
    komp_u = x;
  });
}
inline void komp_zapisz_ust() { komp_nvs(NVS_READWRITE, [](nvs_handle_t h) { nvs_set_blob(h, "ekrany", &komp_u, sizeof(komp_u)); }); }
inline bool komp_wczytaj_uklad(int k, KompEkran &e) {
  bool ok = false;
  e = KompEkran();
  komp_nvs(NVS_READONLY, [&](nvs_handle_t h) {
    size_t r = sizeof(e);
    ok = nvs_get_blob(h, komp_klucz(k).c_str(), &e, &r) == ESP_OK && r == sizeof(e);
  });
  if (!ok) return e = KompEkran(), false;
  return e.napraw();
}
inline void komp_zapisz_uklad(int k) {  // komp_e po zmianie; ekran bez kafelków się chowa
  komp_nvs(NVS_READWRITE, [k](nvs_handle_t h) { nvs_set_blob(h, komp_klucz(k).c_str(), &komp_e, sizeof(komp_e)); });
  const uint8_t t = komp_e.ile ? KT_WLASNY : KT_UKRYTY;
  if (komp_u.tryb[k] == t) return;
  komp_u.tryb[k] = t;
  komp_zapisz_ust();
}

// ---- co jest do pokazania ----
inline bool komp_z_czujnikiem(const Modul &m) { return sync_modul.obecny(m) && m.rola != sync_modul.rola && strstr(m.opis, "°"); }
inline std::string nazwa_modulu(const Modul &m);
inline int komp_miejsce(uint32_t kto) {  // moduł z kafelka na liście modułów w sieci
  for (int i = 0; i < sync_modul.moduly.ile(); i++)
    if (komp_skrot(sync_modul.moduly[i].nazwa) == kto) return i;
  return -1;
}
inline int komp_czujniki(KompEkran &e) {
  auto dodaj = [&](int typ, uint32_t kto = 0) { return e.dodaj(typ, KR_21, kto); };
  for (int i = 0; i < pogoda::CZUJNIKI; i++)
    if (cz_jest(i)) dodaj(i);
  for (int k : {KF_CIS, KF_LICZ1, KF_LICZ2})
    if (kafel_jest(k)) dodaj(k);
  for (const auto &m : sync_modul.moduly)
    if (komp_z_czujnikiem(m)) dodaj(KK_MODUL, komp_skrot(m.nazwa));
  if (e.ile % 2) e.k[e.ile - 1].roz = KR_41;
  return e.ile;
}
// układ, który moduł robi sam
inline void komp_samo(int k, KompEkran &e) {
  e = KompEkran();
  switch (k) {
    case KP_CZUJNIKI: komp_czujniki(e); break;
    case KP_PIEC: e.dodaj(KK_WODA, KR_21), e.dodaj(KK_STAN, KR_21), e.dodaj(KK_ZASOBNIK, KR_41), e.dodaj(KK_WYKRES, KR_41); break;
    case KP_WENT:
      e.dodaj(sync_modul.swieze(M_REKUPERACJA) && !rek.co2() ? (int) KK_WILG : (int) KF_CO2, KR_21), e.dodaj(KF_BIEG, KR_21);
      for (int i = 0; i < REK_PUNKTOW; i++) e.dodaj(KK_KAN0 + i, KR_11);
      e.dodaj(KK_ODZYSK, KR_21), e.dodaj(KK_PRZEPLYW, KR_21);
      break;
    case KP_POGODA:
      e.dodaj(KF_DWOR, KR_22);
      for (int t : {(int) KF_DZIS, (int) KF_JUTRO, (int) KK_POJUTRZE, kafel_jest(KF_CIS) ? (int) KF_CIS : (int) KK_OPADY}) e.dodaj(t, KR_21);
      break;
    default: break;
  }
}
inline bool komp_modul(uint8_t rola) {
  for (const auto &m : sync_modul.moduly)
    if (sync_modul.obecny(m) && m.rola == rola) return true;
  return false;
}
inline bool komp_sa_dane(int k) {  // czy ekran układany sam ma co pokazać
  const int g = widok_glowny();
  if (k == KP_CZUJNIKI) {  // tylko wtedy, gdy jest coś, czego nie widać na ekranie głównym
    KompEkran e;
    const int n = komp_czujniki(e);
    int wlasnych = 0;
    for (int i = 0; i < n; i++) wlasnych += e.k[i].typ < pogoda::CZUJNIKI;
    return n > (g == V_CZUJNIKI ? wlasnych : g == V_ZEGAR ? std::min(wlasnych, 4) : 0);
  }
  if (k == KP_PIEC) return g != V_KOCIOL && komp_modul(M_KOCIOL);
  if (k == KP_WENT) return g != V_REKUPERACJA && (sync_modul.rola == M_REKUPERACJA || komp_modul(M_REKUPERACJA));
  return k == KP_POGODA && internet.jest();
}
inline bool komp_jest(int k) { return !k || komp_u.tryb[k] == KT_WLASNY || (komp_u.tryb[k] == KT_AUTO && komp_sa_dane(k)); }
inline std::string komp_tytul(int k) { return komp_e_nr == k && komp_e.nazwa[0] ? std::string(komp_e.nazwa) : std::string(TL(KP_TXT[k])); }
// jakich danych z innych modułów potrzebują widoczne kafelki
inline bool komp_rek(int t) { return t == KF_BIEG || t == KF_CO2 || (t >= KK_KAN0 && t <= KK_PRZEPLYW); }
inline bool komp_piec(int t) { return t >= KK_WODA && t <= KK_WEGIEL; }
inline bool komp_chce(bool (*jaki)(int)) {
  if (!kui.komp || komp_e_nr != kui.komp) return false;
  for (int i = 0; i < komp_e.ile; i++)
    if (jaki(komp_e.k[i].typ)) return true;
  return false;
}
// gdzie jesteśmy: pełny widok pieca albo rekuperatora liczy się jak jego kompozycja
inline int komp_teraz() {
  if (kui.komp || kui.co == widok_glowny()) return kui.komp;
  return kui.co == V_KOCIOL ? KP_PIEC : kui.co == V_REKUPERACJA ? KP_WENT : KP_GLOWNA;
}
inline int komp_co(int k) { return k == KP_PIEC ? V_KOCIOL : k == KP_WENT ? V_REKUPERACJA : k ? V_ZEGAR : widok_glowny(); }
inline int komp_nowa = -1;
inline void komp_otworz(void *) {
  if (komp_nowa < 0 || kui.jest == V_BRAK) return;
  usun_glowna();
  kui.komp = komp_nowa;
  kui.co = komp_co(kui.komp);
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
  if (!d || komp_ed) return;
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
inline int ksz(int kolumn) { return kolumn * 79 - 4; }
inline void komp_kafel_cb(lv_event_t *e);  // kompozycje_edycja.h
inline void komp_buduj_kafel(lv_obj_t *s, int i, int x, int y, int w, int h) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  const KompKaf &c = komp_e.k[i];
  KompUI &u = kmp.ui[i];
  lv_obj_t *o;
  if (c.typ < pogoda::CZUJNIKI && c.roz != KR_11) {
    u.rys = u.DHT;
    utworz_dht(s, u.d, x, y, w, h, 1 + i);
    o = lv_obj_get_parent(u.d.n);
  } else if (c.typ == KK_WYKRES) {
    u.rys = u.WYKRES;
    o = kui.doby = u_kafel(s, x, y, w, h, A_SPALANIE);
    kui.doby_suma = 0;
    lv_obj_add_event_cb(o, doby_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  } else if (c.roz == KR_21 || c.roz == KR_41) {
    u.rys = u.ZWYKLY;
    utworz_kafel(s, u.k, x, y, w, h, 1 + i);
    o = lv_obj_get_parent(u.k.n);
    if (c.typ == KK_ZASOBNIK) lv_obj_align(u.pas = u_pasek(o, 5), LV_ALIGN_BOTTOM_MID, 0, 0);
  } else {
    o = u_kafel(s, x, y, w, h, A_NIC);
    lv_obj_remove_event_cb(o, akcja_cb);
    lv_obj_add_event_cb(o, akcja_nr_cb, LV_EVENT_CLICKED, (void *) (intptr_t) (1 + i));
    const bool maly = c.roz == KR_11;
    u.rys = maly ? u.MALY : c.typ == KF_DWOR ? u.POGODA : u.DUZY;
    u.k.n = u_napis_xy(o, maly ? 0 : 2, 0, "", F12, 0x8FD3FF);
    u.k.w = u_napis(o, "--", maly ? &lv_font_montserrat_20 : &pogoda::cyfry_48, 0xFFFFFF);
    lv_obj_set_width(u.k.n, maly ? w - 12 : u.rys == u.POGODA ? 88 : w - 14);
    lv_label_set_long_mode(u.k.n, LV_LABEL_LONG_CLIP);
    if (maly) {
      lv_obj_set_style_text_align(u.k.n, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_style_text_align(u.k.w, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_align(u.k.w, LV_ALIGN_BOTTOM_MID, 0, -4);
    } else {
      lv_obj_align(u.k.w, LV_ALIGN_LEFT_MID, 2, 2);
      u.k.o = u_napis(o, "", F12, 0xC8D0D8);
      lv_obj_align(u.k.o, LV_ALIGN_BOTTOM_LEFT, 2, 0);
    }
    if (u.rys == u.POGODA) {
      kmp.ikona = u_pole(o, &st_pusty);
      lv_obj_set_pos(kmp.ikona, 92, 2);
      lv_obj_set_size(kmp.ikona, 50, 50);
      lv_obj_remove_flag(kmp.ikona, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_event_cb(kmp.ikona, komp_ikona_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
    }
  }
  pogoda::klawisz(o);  // każdy kafel coś otwiera, więc wystaje jak klawisz
  for (auto k : {LV_EVENT_PRESSED, LV_EVENT_LONG_PRESSED}) lv_obj_add_event_cb(o, komp_kafel_cb, k, (void *) (intptr_t) i);
}
inline void utworz_edycje(lv_obj_t *s);
inline void utworz_kompozycje(lv_obj_t *s) {
  kui.nl = kui.np = kui.ncz = 0;
  kui.dol = D_LINIA;
  if (!komp_ed || komp_e_nr != kui.komp) {
    if (komp_u.tryb[kui.komp] == KT_AUTO || !komp_wczytaj_uklad(kui.komp, komp_e)) komp_samo(kui.komp, komp_e);
    komp_e_nr = kui.komp;
  }
  if (komp_ed) return utworz_edycje(s);
  naglowek(s, true);
  uint8_t pola[KompEkran::ILE] = {};
  uint16_t wolne = 0;
  komp_e.uloz(pola, &wolne);
  // mało kafelków w jednym rozmiarze: wyższe, żeby dół nie był pusty
  int rz = 0, h = 65;
  bool niskie = true;
  for (int i = 0; i < komp_e.ile; i++) rz = std::max(rz, pola[i] / 4 + KR_WYS[komp_e.k[i].roz]), niskie &= KR_WYS[komp_e.k[i].roz] == 1 && komp_e.k[i].roz != KR_11;
  if (niskie && rz < 3) h = rz == 2 ? 99 : 126;
  if (!(kmp.ui = (KompUI *) calloc(std::max<int>(1, komp_e.ile), sizeof(KompUI)))) return;
  for (int i = 0; i < komp_e.ile; i++) {
    const int kw = KR_SZER[komp_e.k[i].roz], kh = KR_WYS[komp_e.k[i].roz];
    komp_buduj_kafel(s, i, kx(pola[i] % 4), 32 + pola[i] / 4 * (h + 4), ksz(kw), kh * (h + 4) - 4);
  }
}

// ---- dane kafelków ----
struct KompTlo {  // liczone raz na odświeżenie, a nie dla każdego kafelka
  Strona piec;
  bool rek_ok = false, ot = false;
};
inline std::string komp_nazwa(const KompKaf &c) {
  if (c.nazwa[0]) return c.nazwa;
  if (c.typ < KF_ILE) return kafel_nazwa(c.typ);
  if (c.typ >= KK_KAN0 && c.typ <= KK_KAN3) return TL(PUNKT_TXT[c.typ - KK_KAN0]);
  if (c.typ == KK_MODUL) {
    const int m = komp_miejsce(c.kto);
    return m < 0 ? std::string(TL("Modul")) : nazwa_modulu(sync_modul.moduly[m]);
  }
  static const char *const N[] = {"Woda", "Stan pieca", "Zasobnik", "Wykres spalania", "Spaliny", "Wegiel dzis"};
  static const char *const R[] = {"Wilgotnosc", "Odzysk", "Przeplyw", "Pojutrze", "Opady"};
  return TL(c.typ <= KK_WEGIEL ? N[c.typ - KK_WODA] : R[c.typ - KK_WILG]);
}
inline void komp_karta(Karta &k, const KompKaf &c, const KompTlo &t) {
  const RekDane &d = rek.d;
  const auto procent = [&](float v) { return t.rek_ok && !std::isnan(v) ? esphome::str_sprintf("%.0f%%", v) : std::string("--"); };
  const Strona &p = t.piec;
  k = {"", "", "--"};
  switch (c.typ) {
    case KK_WODA:
      k = p.l[1];
      if (!std::isnan(kui.o.powrot) && !std::isnan(kui.o.spaliny)) k.o = TL("powrot ") + esphome::str_sprintf("%.0f°", kui.o.powrot);  // spaliny są w nagłówku i na swoim kafelku
      break;
    case KK_STAN:
      k = p.l[0];
      k.akcja = k.akcja == A_PODLACZ ? A_PODLACZ : A_KOMP_PELNY;
      if (c.nazwa[0]) k.n = c.nazwa;
      return;  // nazwa to stan: PALI, STOI
    case KK_ZASOBNIK:
      k = {"", p.stan, p.duze == "--" ? p.duze : p.duze + " kg", p.kd};
      k.akcja = A_ZASYP;
      break;
    case KK_SPALINY: k = {"", "", stopnie(kui.o.spaliny)}, k.akcja = A_KOMP_PELNY; break;
    case KK_WEGIEL: k = p.p[0]; break;
    case KK_KAN0: case KK_KAN0 + 1: case KK_KAN0 + 2: case KK_KAN3: {
      const int i = c.typ - KK_KAN0;
      k = {"", t.rek_ok && !std::isnan(d.p[i].h) && d.p[i].h > 0 ? esphome::str_sprintf("wilg. %.0f%%", d.p[i].h) : std::string(""), t.rek_ok ? stopnie(d.p[i].t) : std::string("--"), i == PR_WYRZUT && d.obl ? 0xFF5050u : 0xFFFFFFu};
      if (i >= PR_WYCIAG) k.kn = 0xFF9F80;
      k.akcja = A_AKW0 + i;
      break;
    }
    case KK_WILG: k = {"", TL("z domu"), procent(d.p[PR_WYCIAG].h)}, k.akcja = A_AKW0 + PR_WYCIAG; break;
    case KK_ODZYSK: k = {"", t.rek_ok ? esphome::str_sprintf("%.0f W", rek.moc()) : std::string(""), procent(d.sprawnosc)}, k.akcja = A_AKW_WYKRES; break;
    case KK_PRZEPLYW:
      k = {"", t.ot && rek.ot.wywiew >= 0 ? TL("wywiew ") + std::to_string(rek.ot.wywiew) : std::string("m3/h"),
           t.rek_ok ? std::to_string(t.ot && rek.ot.nawiew >= 0 ? (int) rek.ot.nawiew : (int) rek.przeplyw()) : std::string("--")};
      k.akcja = t.ot ? A_REK_OT : A_KOMP_PELNY;
      break;
    case KK_POJUTRZE:
      if (internet.jest()) karta_pogody(k, 3);
      k.akcja = A_PROGNOZA;
      if (!c.nazwa[0] && internet.jest()) return;  // nazwa = dzień tygodnia
      break;
    case KK_OPADY: k = {"", TL("dzis"), internet.jest() ? esphome::str_sprintf("%d%%", internet.p.opad[0]) : std::string("--")}, k.akcja = A_PROGNOZA; break;
    case KK_MODUL: {
      const int m = komp_miejsce(c.kto);
      if (m >= 0 && sync_modul.obecny(sync_modul.moduly[m])) karta_modulu(k, m);
      else k.o = TL("brak w sieci"), k.kw = 0x8A949E;
      k.akcja = A_MODULY;
      break;
    }
    default:
      karta_kafla(k, c.typ);
      if (c.typ == KF_BIEG || (c.typ == KF_CO2 && t.rek_ok)) k.akcja = A_KOMP_PELNY;
      return;
  }
  k.n = komp_nazwa(c);
}
// największa czcionka, w której napis się mieści; duże cyfry nie mają liter
inline void komp_czcionka(lv_obj_t *l, const std::string &t, int szer, bool maly) {
  static const lv_font_t *const F[] = {&pogoda::cyfry_48, &pogoda::cyfry_28, &lv_font_montserrat_20, &lv_font_montserrat_16, &lv_font_montserrat_14, &lv_font_montserrat_12};
  const bool cyfry = t.find_first_not_of("0123456789-.,%°/ ") == std::string::npos;
  int i = t.find('\n') != std::string::npos ? 5 : maly || !cyfry ? 2 : 0;
  while (i < 5 && szer_tekstu(F[i], t) > szer) i++;
  if (lv_obj_get_style_text_font(l, LV_PART_MAIN) != F[i]) lv_obj_set_style_text_font(l, F[i], 0);
}
inline void odswiez_kompozycje() {
  if (komp_ed || !kmp.ui) return;
  if (komp_u.tryb[kui.komp] == KT_AUTO) {  // czujnik albo moduł przybył lub zniknął
    KompEkran e;
    komp_samo(kui.komp, e);
    if (!e.te_same(komp_e)) {
      komp_nowa = e.ile ? kui.komp : (int) KP_GLOWNA;
      lv_async_call(komp_otworz, nullptr);
      return;
    }
  }
  KompTlo t;
  if (kui.komp == KP_PIEC || komp_chce(komp_piec)) dane_kociol(t.piec);
  t.rek_ok = sync_modul.swieze(M_REKUPERACJA);
  t.ot = t.rek_ok && rek.ot_jest(esphome::millis());
  for (int i = 0; i < komp_e.ile; i++) {
    const KompKaf &c = komp_e.k[i];
    KompUI &u = kmp.ui[i];
    if (u.rys == u.DHT) {
      odswiez_dht(u.d, c.typ, 1 + i);
      continue;
    }
    if (u.rys == u.WYKRES) {
      odswiez_doby();
      continue;
    }
    Karta k;
    komp_karta(k, c, t);
    if (u.rys == u.ZWYKLY) {
      odswiez_kafel(u.k, k, 1 + i);
      if (c.typ != KK_ZASOBNIK) continue;
      u_kolor(u.k.o, t.piec.ks);
      const float p = t.piec.duze == "--" ? NAN : proc_zasobnika();
      u_bar(u.pas, p, kolor_zasobnika(p));
      continue;
    }
    kui.akc[1 + i] = k.akcja;
    if (u.rys == u.POGODA && internet.jest()) {
      k.w = esphome::str_sprintf("%.0f°", internet.p.teraz + 0.0f);
      k.o += std::string("\n") + TL("wiatr ") + esphome::str_sprintf("%.0f km/h", internet.p.wiatr);
      if (kmp.ikona_kod != (int8_t) internet.p.kod) lv_obj_invalidate(kmp.ikona);
      kmp.ikona_kod = internet.p.kod;
    }
    komp_czcionka(u.k.w, k.w, lv_obj_get_style_width(lv_obj_get_parent(u.k.w), LV_PART_MAIN) - 12, u.rys == u.MALY);
    u_txt(u.k.n, k.n), u_txt(u.k.w, k.w);
    u_kolor(u.k.n, k.kn), u_kolor(u.k.w, k.kw);
    if (u.k.o) u_txt(u.k.o, k.o);
  }
  // nagłówek: co to za ekran, a pod spodem jego stan
  std::string pod = uklad.u.nazwa;
  if (kui.komp == KP_PIEC) pod = std::isnan(kui.o.spaliny) ? std::string("") : TL("spaliny ") + esphome::str_sprintf("%.0f°", kui.o.spaliny);
  if (kui.komp == KP_POGODA) pod = uklad.u.miasto;
  if (kui.komp == KP_WENT) {
    const char *opor = t.ot ? rek_ot_opor() : "";
    pod = !t.rek_ok ? std::string(TL("lacze...")) : rek.d.obl ? std::string(TL("OBLODZENIE!")) : *opor ? std::string(TL("duzy opor!")) : t.ot && rek.ot.stan != 255 && rek.ot.stan & 0x20 ? std::string(TL("filtr do wymiany")) : std::string(harm_opis());
  }
  u_txt(kui.nazwa, komp_tytul(kui.komp));
  u_txt(kui.podnazwa, pod);
}
