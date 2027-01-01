#pragma once
// =====================================================================
//  Zmiana kompozycji na ekranie (v1.0): przytrzymanie kafelka, lista ekranów i propozycja po wykryciu modułów.
//  Dołączany z ekrany.h w środku namespace kolaj. Każda zmiana jest od razu zapisana, więc przerwana edycja nic nie psuje.
// =====================================================================
inline void przebuduj(void *);
inline void kafel_nazwij(int k, const std::string &t);
inline int komp_zazn = -1;       // zaznaczony kafelek
inline bool komp_zam = false;    // następny stuknięty zamienia się z zaznaczonym
inline bool komp_prop = false;   // lista ekranów otwarta jako propozycja
inline const char *komp_kom = "";
enum { KE_DODAJ = 100, KE_ZAMIEN, KE_ROZMIAR, KE_NAZWA, KE_USUN, KE_GOTOWE, KE_TYTUL };

inline void komp_od_nowa() {
  komp_nowa = kui.komp;
  lv_async_call(komp_otworz, nullptr);
}
inline void komp_edytuj(int k) {
  komp_ed = true, komp_zam = false, komp_zazn = -1, komp_kom = "";
  if (komp_e_nr != k) komp_e_nr = -1;
  kui.komp = k;
  kui.co = komp_co(k);
  if (kui.jest != V_BRAK) komp_od_nowa();  // z listy ekranów: zbuduje się przy powrocie
}
// przytrzymanie kafelka = edycja; a na co dzień dane do wykresu bierze się z modułu, do którego kafelek należy
inline void komp_kafel_cb(lv_event_t *e) {
  const int t = komp_e.k[(int) (intptr_t) lv_event_get_user_data(e)].typ;
  if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
    kui.co = kui.jest = komp_rek(t) ? (int) V_REKUPERACJA : komp_piec(t) ? (int) V_KOCIOL : komp_co(kui.komp);
    return;
  }
  if (domownicy.dzieci()) return;
  lv_indev_wait_release(lv_indev_active());
  if (domownicy.zamkniete(E_EKRANY)) return kui.akcja(A_EKRANY);  // najpierw PIN serwisu
  komp_edytuj(kui.komp);
}
inline void komp_nazwij(const std::string &t) {  // z klawiatury: kafelek albo cały ekran
  if (komp_zazn >= 0 && komp_zazn < komp_e.ile) {
    KompKaf &c = komp_e.k[komp_zazn];
    if (c.typ < KF_ILE) return kafel_nazwij(c.typ, t);  // ta sama nazwa wszędzie
    Uklad::ustaw(c.nazwa, sizeof(c.nazwa), t);
  } else {
    Uklad::ustaw(komp_e.nazwa, sizeof(komp_e.nazwa), t);
  }
  komp_zapisz_uklad(komp_e_nr);
}
inline std::string komp_do_zmiany() { return komp_zazn >= 0 && komp_zazn < komp_e.ile ? komp_nazwa(komp_e.k[komp_zazn]) : komp_tytul(komp_e_nr); }
inline void komp_ed_cb(lv_event_t *e) {
  const int n = (int) (intptr_t) lv_event_get_user_data(e);
  const bool zazn = komp_zazn >= 0 && komp_zazn < komp_e.ile;
  bool zmiana = false;
  komp_kom = "";
  if (n < KE_DODAJ) {
    if (komp_zam && zazn && n != komp_zazn) {
      zmiana = komp_e.zamien(komp_zazn, n);
      komp_kom = zmiana ? "" : "Tak sie nie zmieszcza";
      if (zmiana) komp_zazn = n;
    } else {
      komp_zazn = komp_zazn == n ? -1 : n;
    }
    komp_zam = false;
  } else if (n == KE_DODAJ) {
    return kui.akcja(A_KOMP_DODAJ);
  } else if (n == KE_GOTOWE) {
    komp_ed = false;
    komp_zazn = -1;
    if (!komp_jest(kui.komp)) kui.komp = KP_GLOWNA;
  } else if (n == KE_TYTUL || n == KE_NAZWA) {
    if (n == KE_TYTUL) komp_zazn = -1;
    return kui.akcja(A_KOMP_NAZWA);
  } else if (!zazn) {
    komp_kom = "Najpierw stuknij kafelek";
  } else if (n == KE_ZAMIEN) {
    komp_zam = !komp_zam;
    komp_kom = komp_zam ? "Stuknij drugi kafelek" : "";
  } else if (n == KE_ROZMIAR) {
    zmiana = komp_e.rozmiar(komp_zazn);
    komp_kom = zmiana ? "" : "Nie ma miejsca";
  } else if (n == KE_USUN) {
    zmiana = komp_e.usun(komp_zazn);
    komp_zazn = -1;
  }
  if (zmiana) komp_zapisz_uklad(kui.komp);
  komp_od_nowa();
}
inline void utworz_edycje(lv_obj_t *s) {
  const lv_font_t *F12 = &lv_font_montserrat_12, *F14 = &lv_font_montserrat_14;
  lv_obj_t *o = u_pole(s, &st_pusty);  // tytuł: stuknięcie zmienia nazwę ekranu
  lv_obj_set_pos(o, 0, 0);
  lv_obj_set_size(o, 246, 32);
  lv_obj_add_event_cb(o, komp_ed_cb, LV_EVENT_CLICKED, (void *) (intptr_t) KE_TYTUL);
  const std::string tyt = *komp_kom ? std::string(TL(komp_kom)) : TL("Edycja: ") + komp_tytul(kui.komp);
  u_napis_xy(o, 8, 7, tyt.c_str(), F14, *komp_kom ? 0xFFD166 : 0xFFFFFF);
  auto klaw = [&](const char *t, int x, int y, int w, int nr, uint32_t kol = 0) {
    lv_obj_t *b = u_przycisk(s, t, komp_ed_cb, LV_EVENT_CLICKED, nr, kol, F12);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, 28);
  };
  klaw("Gotowe", 250, 2, 66, KE_GOTOWE, 0x1E88E5);
  uint8_t pola[KompEkran::ILE] = {};
  uint16_t wolne = 0;
  komp_e.uloz(pola, &wolne);
  auto pole = [&](int p, int kw, int kh, int nr) {
    lv_obj_t *k = u_pole(s, &st_karta);
    lv_obj_set_pos(k, kx(p % 4), 34 + p / 4 * 57);
    lv_obj_set_size(k, ksz(kw), kh * 57 - 4);
    lv_obj_add_event_cb(k, komp_ed_cb, LV_EVENT_CLICKED, (void *) (intptr_t) nr);
    pogoda::klawisz(k);
    return k;
  };
  for (int i = 0; i < komp_e.ile; i++) {
    const KompKaf &c = komp_e.k[i];
    const int kw = KR_SZER[c.roz], kh = KR_WYS[c.roz];
    lv_obj_t *k = pole(pola[i], kw, kh, i);
    lv_obj_t *a = u_napis_xy(k, 2, 4, komp_nazwa(c).c_str(), F12, i == komp_zazn ? 0xFFD166 : 0x8FD3FF);
    lv_obj_set_width(a, ksz(kw) - 14);
    lv_label_set_long_mode(a, LV_LABEL_LONG_CLIP);
    u_napis_xy(k, 2, 22, esphome::str_sprintf("%d x %d", kw, kh).c_str(), F12, 0x8A949E);
    if (i != komp_zazn) continue;
    lv_obj_set_style_outline_width(k, 2, 0);
    lv_obj_set_style_outline_color(k, barwa(0xFFD166), 0);
    lv_obj_set_style_outline_pad(k, 0, 0);
  }
  if (wolne && komp_e.ile < KompEkran::ILE) {
    const int p = __builtin_ctz(wolne);
    const bool dwa = p % 4 < 3 && wolne >> (p + 1) & 1;
    lv_obj_t *k = pole(p, dwa ? 2 : 1, 1, KE_DODAJ);
    const std::string plus = dwa ? LV_SYMBOL_PLUS " " + std::string(TL("Dodaj kafelek")) : std::string(LV_SYMBOL_PLUS);
    lv_obj_center(u_napis(k, plus.c_str(), dwa ? F12 : F14, 0x9BE38F));
  }
  static const char *const T[4] = {"Zamien", "Rozmiar", "Nazwa", "Usun"};
  for (int i = 0; i < 4; i++) klaw(T[i], kx(i), 207, 75, KE_ZAMIEN + i, i == 3 ? 0xB23A3A : i == 0 && komp_zam ? 0x1E88E5 : 0);
}

// ---------------------------------------------------------------------
//  Lista kafelków do dodania: tylko to, co jest w tym module i w sieci
// ---------------------------------------------------------------------
inline bool komp_do_dodania(int t) {
  const bool r = sync_modul.rola == M_REKUPERACJA || komp_modul(M_REKUPERACJA);
  if (komp_rek(t)) return r;
  if (komp_piec(t)) return sync_modul.rola == M_KOCIOL || komp_modul(M_KOCIOL);
  if (t == KK_POJUTRZE || t == KK_OPADY) return internet.jest();
  return t < KF_ILE && kafel_jest(t);
}
inline const char *buduj_kompdodaj(lv_obj_t *l) {
  lv_obj_t *r = nullptr;
  int n = 0;
  auto dodaj = [&](const KompKaf &c, int akcja) {
    if (komp_e.ma(c.typ, c.kto)) return;
    if (n++ % 2 == 0) r = u_rzad(l, 34);
    lv_obj_t *k = u_kafel(r, 0, 0, 149, 34, akcja);
    lv_obj_t *a = u_napis(k, komp_nazwa(c).c_str(), &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_set_width(a, 135);
    lv_label_set_long_mode(a, LV_LABEL_LONG_CLIP);
    lv_obj_align(a, LV_ALIGN_LEFT_MID, 0, 0);
  };
  for (int t = 0; t < KK_MODUL; t++) {
    if (!komp_typ_zna(t) || !komp_do_dodania(t)) continue;
    KompKaf c;
    c.typ = t;
    dodaj(c, A_KOMP_DOD0 + t);
  }
  for (int i = 0; i < sync_modul.moduly.ile(); i++) {
    if (!komp_z_czujnikiem(sync_modul.moduly[i])) continue;
    KompKaf c;
    c.typ = KK_MODUL, c.kto = komp_skrot(sync_modul.moduly[i].nazwa);
    dodaj(c, A_KOMP_DOD0 + KK_ILE + i);
  }
  u_opis(l, n ? "Stuknij, co dodac. Rozmiar zmienisz potem." : "Wszystko, co modul widzi, jest juz na tym ekranie.");
  return TL("Dodaj kafelek");
}

// ---------------------------------------------------------------------
//  Lista ekranów: które pokazywać i wejście do edycji; raz otwiera się sama, gdy pojawi się coś nowego
// ---------------------------------------------------------------------
inline uint8_t komp_nieznane() {
  uint8_t n = 0;
  for (int k = 1; k < KP_MOJ; k++)
    if (!(komp_u.znane >> k & 1) && komp_u.tryb[k] == KT_AUTO && komp_sa_dane(k)) n |= 1 << k;
  return n;
}
inline uint8_t komp_nowe = 0;  // podświetlone na liście
inline void komp_poznane() {
  komp_nowe = komp_nieznane();
  if (!komp_nowe) return;
  komp_u.znane |= komp_nowe;
  komp_zapisz_ust();
}
inline const char *buduj_ekrany(lv_obj_t *l) {
  u_opis(l, komp_prop ? "Modul znalazl cos nowego i ulozyl z tego ekrany. Wybierz, ktore chcesz widziec." : "Ekrany obok glownego, przesuwane palcem w bok.", komp_prop ? 0xFFD166 : 0x8A949E);
  for (int k = 1; k < KP_ILE; k++) {
    const int t = komp_u.tryb[k];
    const bool dane = k != KP_MOJ && komp_sa_dane(k), widac = komp_jest(k);
    if (komp_prop && !dane && t != KT_WLASNY) continue;
    lv_obj_t *r = u_rzad(l, 38);
    std::string n = TL(KP_TXT[k]), o = TL(!dane && k != KP_MOJ ? "teraz nie ma co pokazac" : t == KT_UKRYTY ? "ukryty" : k == KP_MOJ ? "pusty, uloz go sam" : "uklada sie sam");
    KompEkran e;
    if (t != KT_AUTO && komp_wczytaj_uklad(k, e)) {
      if (e.nazwa[0]) n = e.nazwa;
      if (t == KT_WLASNY) o = TL("wlasny, kafelkow: ") + std::to_string(e.ile);
    }
    const bool samo = t == KT_WLASNY && k != KP_MOJ;
    lv_obj_t *b = u_kafel_opis(r, samo ? 208 : 250, 38, n, o, A_EKR_ED0 + k, false);
    if (komp_nowe >> k & 1) lv_obj_set_style_text_color(lv_obj_get_child(b, 0), barwa(0xFFD166), 0);
    if (samo) lv_obj_set_size(u_przycisk(r, LV_SYMBOL_REFRESH, akcja_cb, LV_EVENT_CLICKED, A_EKR_AUTO0 + k), 38, 38);
    lv_obj_set_size(u_przycisk(r, widac ? "TAK" : "NIE", akcja_cb, LV_EVENT_CLICKED, A_EKR_WL0 + k, widac ? 0x1E88E5 : 0, &lv_font_montserrat_12), 44, 38);
  }
  if (komp_prop) u_przycisk_szer(l, "Gotowe", LV_EVENT_CLICKED, A_EKR_GOTOWE, 0x1E88E5);
  u_opis(l, "Stuknij nazwe, zeby zmienic kafelki. To samo zrobi przytrzymanie kafelka na ekranie. Strzalki = z powrotem uklad sam.");
  return komp_prop ? TL("Nowe ekrany") : TL("Ekrany");
}
// kiedy pokazać propozycję: ktoś przed chwilą dotykał ekranu, ale nic teraz nie robi
inline bool komp_pora() {
  const uint32_t cisza = lv_display_get_inactive_time(nullptr);
  return esphome::millis() > 90000 && !kui.komp && kui.co == widok_glowny() && cisza > 4000 && cisza < 20000 && !pogoda::pokaz && !domownicy.dzieci() && !domownicy.zamkniete(E_EKRANY) && komp_nieznane();
}
// otworz(0) = ekran główny
inline void ekr_akcja(int a, void (*otworz)(int)) {
  if (a == A_EKRANY) return komp_prop = false, komp_poznane(), otworz(E_EKRANY);
  if (a == A_EKR_GOTOWE) return komp_prop = false, otworz(0);
  if (a == A_KOMP_DODAJ) return otworz(E_KOMPDOD);
  if (a >= A_KOMP_DOD0) {
    const int t = a - A_KOMP_DOD0;
    const bool modul = t >= KK_ILE;
    if (modul && t - KK_ILE >= sync_modul.moduly.ile()) return;
    const bool ok = modul ? komp_e.dodaj_gdzie_wejdzie(KK_MODUL, komp_skrot(sync_modul.moduly[t - KK_ILE].nazwa), nazwa_modulu(sync_modul.moduly[t - KK_ILE]).c_str()) : komp_e.dodaj_gdzie_wejdzie(t);
    komp_kom = ok ? "" : "Nie ma miejsca";
    komp_zam = false, komp_zazn = ok ? komp_e.ile - 1 : -1;
    if (ok) komp_zapisz_uklad(komp_e_nr);
    return otworz(0);
  }
  if (a >= A_EKR_ED0 && a < A_EKR_WL0) {
    komp_edytuj(a - A_EKR_ED0);
    return otworz(0);
  }
  const int k = a >= A_EKR_AUTO0 ? a - A_EKR_AUTO0 : a - A_EKR_WL0;
  if (k < 1 || k >= KP_ILE) return;
  uint8_t &t = komp_u.tryb[k];
  if (a >= A_EKR_AUTO0) {
    t = KT_AUTO;
  } else if (t != KT_UKRYTY && komp_jest(k)) {
    t = KT_UKRYTY;
  } else {
    KompEkran e;
    t = komp_wczytaj_uklad(k, e) && e.ile ? KT_WLASNY : KT_AUTO;
    if (k == KP_MOJ && t == KT_AUTO) {  // pusty: od razu do układania
      komp_edytuj(k);
      return otworz(0);
    }
  }
  komp_e_nr = -1;
  komp_zapisz_ust();
  lv_async_call(przebuduj, nullptr);
}
