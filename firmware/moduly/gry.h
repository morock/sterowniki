#pragma once
// Gry (Menu -> Gry): Bomba, Potworki, Saper, Memory.
// Plansza to jeden rysowany element, a nie przycisk na każde pole: na 2,8" (bez PSRAM) 49 przycisków z napisami
// odświeżanych co 200 ms zajmowało i dzieliło pamięć, co kończyło się restartem w trakcie gry.

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include "jezyk.h"
#include "esp_system.h"
#include "wyniki.h"

namespace kolaj {

enum Gra : uint8_t { G_BRAK, G_BOMBA, G_POTWORKI, G_SAPER, G_MEMORY, G_RANKING };
class Gry;
extern std::unique_ptr<Gry> gry_p;

class Gry {
 public:
  Gra gra = G_BRAK;
  bool wygrana = false, przegrana = false;

  void start(Gra g) {
    gra = g;
    wygrana = przegrana = false;
    start_ms = millis();
    if (g == G_BOMBA) start_bomba();
    if (g == G_POTWORKI) start_potworki();
    if (g == G_SAPER) start_saper();
    if (g == G_MEMORY) start_memory();
    if (g == G_RANKING) wyniki.pytaj = true, licz_ranking_();
  }

  // co 200 ms
  void tick() {
    if (gra == G_BRAK) return;
    if (gra == G_RANKING) {  // przyszły wyniki z innego modułu
      if (!plansza || kui.otwarty != E_GRY) return;
      if (millis() - rank_pyt >= 5000) rank_pyt = millis(), wyniki.pytaj = true;  // otwarty ranking dopytuje, aż wszystko dojdzie
      if (!wyniki.nowe) return;
      licz_ranking_();
      lv_obj_invalidate(plansza);
      return;
    }
    if (!wygrana && !przegrana) {
      if (gra == G_BOMBA && millis() - start_ms >= POZIOM[poziom].sek * 1000u) wybuch_();
      if (gra == G_POTWORKI) tick_potworki_();
      if (gra == G_MEMORY) tick_memory_();
    }
    odswiez();
  }

  void odswiez() {
    if (!status || kui.otwarty != E_GRY) return;
    if (gra == G_BOMBA) odswiez_bomba();
    if (gra == G_POTWORKI) odswiez_potworki();
    if (gra == G_SAPER) odswiez_saper();
    if (gra == G_MEMORY) odswiez_memory();
  }

  void buduj(lv_obj_t *l) {
    status = task = plansza = tryb = bomby = sap_poz = nullptr;
    for (auto &x : bomba_przycisk) x = nullptr;
    for (auto &x : ust) x = nullptr;
    if (gra == G_BRAK) {
      const std::string kto = pogoda::pokaz ? "Ola" : wyniki.kto();
      u_napis(l, (kto.empty() ? "Gosc: wyniki bez zapisu" : TL("Gra: ") + kto).c_str(), &lv_font_montserrat_16, 0xFFFFFF);
      static const struct { const char *t; int a; uint32_t k; } G[4] = {{"Bomba", A_GRA_BOMBA, 0xB23A3A}, {"Potworki", A_GRA_POTWORKI, 0x1E88E5},
                                                                      {TL("Saper"), A_GRA_SAPER, 0x2E7D32}, {"Memory", A_GRA_MEMORY, 0xC9A000}};
      lv_obj_t *r = nullptr;
      for (int i = 0; i < 4; i++) {
        if (i % 2 == 0) r = u_rzad(l, 52);
        lv_obj_t *b = u_przycisk(r, G[i].t, akcja_cb, LV_EVENT_CLICKED, G[i].a, G[i].k, &lv_font_montserrat_16);
        lv_obj_set_size(b, 10, 50);
        lv_obj_set_flex_grow(b, 1);
      }
      r = u_rzad(l, 32);
      lv_obj_set_flex_grow(u_przycisk(r, "Ranking", akcja_cb, LV_EVENT_CLICKED, A_GRA_RANKING, 0x6A4FB3), 1);
      lv_obj_set_flex_grow(u_przycisk(r, kto.empty() ? "Zaloguj" : "Wyloguj", akcja_cb, LV_EVENT_CLICKED, kto.empty() ? A_GRA_ZALOGUJ : A_GRA_WYLOGUJ), 1);
      return;
    }
    if (gra == G_RANKING) return buduj_ranking(l);
    if (gra == G_BOMBA) buduj_bomba(l);
    if (gra == G_POTWORKI) buduj_potworki(l);
    if (gra == G_SAPER) buduj_saper(l);
    if (gra == G_MEMORY) buduj_memory(l);
    odswiez();
  }

  // przyciski w grze; ekran nie jest budowany od nowa
  enum Przycisk : int { P_NOWA, P_TRYB, P_BOMBY, P_POTWORKI, P_ILE, P_CZAS, P_SAPER, P_MEMORY, P_MEM_KONIEC, P_MEM_DALEJ, P_R_GRA, P_R_POZIOM, P_R_MOJE, P_POZIOM0, P_BOMBA0 = P_POZIOM0 + 5 };
  void przycisk(int p) {
    if (p >= P_BOMBA0) {
      if (!wygrana && !przegrana) klik_bomba(p - P_BOMBA0);
    } else if (p >= P_POZIOM0) {
      poziom = p - P_POZIOM0;
      start(gra);
    } else if (p >= P_R_GRA) {
      if (p == P_R_GRA) rank_gra = rank_gra == GIER - 1 ? -1 : rank_gra + 1;
      if (p == P_R_POZIOM) rank_poziom++;
      if (rank_poziom >= POZIOMOW) rank_poziom = -1;
      if (p == P_R_MOJE) rank_moje = !rank_moje;
      licz_ranking_();
      napisy_ranking_();
    } else if (p == P_NOWA) start(gra);
    else if (p == P_SAPER) {
      saper_poziom = (saper_poziom + 1) % POZIOMOW;
      start(gra);
    }
    else if (p == P_MEMORY) {
      mem_poziom = (mem_poziom + 1) % POZIOMOW;
      start(gra);
    }
    else if (p == P_MEM_KONIEC || p == P_MEM_DALEJ) decyzja_memory_(p == P_MEM_DALEJ);
    else if (p == P_TRYB) saper_flaga = !saper_flaga;
    else if (p == P_BOMBY) saper_pokaz = !saper_pokaz;
    else {
      if (p == P_POTWORKI) pot_poziom = (pot_poziom + 1) % POZIOMOW;
      if (p == P_ILE) pot_ile = pot_ile % 4 + 1;
      if (p == P_CZAS) pot_czas = (pot_czas + 1) % 4;
      start(gra);  // zmienione zasady = nowa gra
    }
    if (plansza) lv_obj_invalidate(plansza);
    odswiez();
  }
  void pole(int i) {
    if (wygrana || przegrana) return;
    if (gra == G_POTWORKI) klik_potworki(i);
    if (gra == G_SAPER) klik_saper(i);
    if (gra == G_MEMORY) klik_memory(i);
    if (plansza) lv_obj_invalidate(plansza);
    odswiez();
  }

 private:
  friend class GryPamiec;
  static constexpr const char *NAZWY[GIER] = {"Bomba", "Potworki", "Saper", "Memory"};
  static uint32_t los(uint32_t n) { return esp_random() % n; }

  // ---- Bomba ----
  struct Poziom { const char *nazwa; uint8_t zadan, sek; };
  static constexpr Poziom POZIOM[POZIOMOW] = {{"Latwy", 3, 90}, {"Sredni", 3, 50}, {"Trudny", 4, 35}, {"Ekstremalny", 10, 30}, {"Koszmarny", 15, 42}};
  static constexpr uint16_t BAZA[POZIOMOW] = {100, 200, 300, 500, 800};  // punkty za wygraną: Bomba i Saper
  uint8_t poziom = 0;
  uint32_t etap_ms = 0, koniec_ms = 0;  // początek zadania i chwila końca gry
  uint16_t etapy[15] = {};             // czas każdego zadania, 0,1 s
  int bomba_nr = 0, bomba_typ = 0, bomba_pozycja = 0;  // typ: 0 = kabel, 1 = cztery cyfry, 2 = trzy litery, 3 = działanie
  uint8_t bomba_kod[4] = {};
  // Koszmarny: jedno z zadań (losowe miejsce) to działanie z matematyki i cztery wyniki do wyboru
  int bomba_spec = -1;
  uint8_t mat_a = 0, mat_b = 0, mat_odp[4] = {};
  char mat_znak = '+';

  void start_bomba() {
    bomba_nr = 0;
    etap_ms = start_ms;
    bomba_spec = poziom == 4 ? (int) los(POZIOM[poziom].zadan) : -1;
    zadanie_(bomba_spec == 0 ? 3 : 0);
  }
  int mat_wynik_() const { return mat_znak == '+' ? mat_a + mat_b : mat_znak == '-' ? mat_a - mat_b : mat_a * mat_b; }
  void dzialanie_() {
    mat_znak = "+-x"[los(3)];
    if (mat_znak == '+') mat_a = 11 + los(49), mat_b = 5 + los(36);          // do 99
    else if (mat_znak == '-') mat_a = 30 + los(70), mat_b = 5 + los(21);     // wynik od 5
    else mat_a = 3 + los(7), mat_b = 3 + los(7);
    const int w = mat_wynik_();
    static const int8_t O[8] = {-10, -3, -2, -1, 1, 2, 3, 10};
    bomba_kod[0] = los(4);
    for (int i = 0; i < 4; i++) {
      bool zle = i != bomba_kod[0];
      if (!zle) mat_odp[i] = w;
      while (zle) {
        const int x = w + O[los(8)];
        zle = x < 1;
        for (int k = 0; k < i; k++) zle |= mat_odp[k] == x;
        mat_odp[i] = x;
      }
    }
  }
  std::string dzialanie_txt_() const { return esphome::str_sprintf("%d %c %d", mat_a, mat_znak, mat_b); }
  void zadanie_(int typ) {
    bomba_typ = typ;
    bomba_pozycja = 0;
    for (auto &x : bomba_kod) x = los(typ == 1 ? 4 : 3);
    if (typ == 3) dzialanie_();
  }
  void klik_bomba(int i) {
    if (gra != G_BOMBA) return;
    if (i != bomba_kod[bomba_pozycja]) return wybuch_();
    static const uint8_t ILE[4] = {1, 4, 3, 1};
    if (++bomba_pozycja < ILE[bomba_typ]) return;
    const uint32_t t = millis();
    etapy[bomba_nr] = (t - etap_ms + 50) / 100;
    etap_ms = t;
    if (++bomba_nr >= POZIOM[poziom].zadan) koniec_bomba_(true);
    else zadanie_(bomba_nr == bomba_spec ? 3 : bomba_nr < 3 ? bomba_nr : (bomba_typ + 1 + (int) los(2)) % 3);  // dalej losowo, nigdy dwa razy to samo
  }
  void koniec_bomba_(bool ok) {
    (ok ? wygrana : przegrana) = true;
    koniec_ms = millis();
    const uint32_t limit = POZIOM[poziom].sek * 1000u, czas = std::min(koniec_ms - start_ms, limit);
    // do 2x więcej punktów za zapas czasu
    wyniki.dodaj(0, poziom, ok ? BAZA[poziom] + (int) (BAZA[poziom] * (limit - czas) / limit) : 0, ok, std::max<uint32_t>(1, czas / 100));
  }
  void wybuch_() {
    if (gra == G_BOMBA) koniec_bomba_(false);
    przegrana = true;
    if (dzwieki.graj) dzwieki.graj(dzwieki.u.glosnosc, "a:d=8,o=5,b=180:c7,p,c7,p,c7");
  }

  // ---- Potworki ----
  static constexpr uint16_t TEMPO[POZIOMOW] = {1200, 700, 500, 350, 250};  // ms, po tylu znika potworek
  static constexpr uint8_t MNOZNIK[POZIOMOW] = {3, 5, 8, 13, 20};               // punkty za trafienie
  static constexpr uint8_t CZASY[4] = {30, 60, 90, 15};              // s
  uint8_t pot_poziom = 1, pot_ile = 1, pot_czas = 0;
  int pot_punkty = 0, pot_bledy = 0, pot_uciekly = 0, pot_zly = -1;
  uint32_t pot_do[9] = {}, pot_zly_ms = 0;  // do kiedy potworek siedzi w polu, 0 = puste

  void start_potworki() {
    pot_punkty = pot_bledy = pot_uciekly = 0;
    pot_zly = -1;
    for (auto &x : pot_do) x = 0;
    for (int i = 0; i < pot_ile; i++) nowy_potworek_(-1);
  }
  void nowy_potworek_(int poza) {
    int i;
    do i = los(9);
    while (pot_do[i] || i == poza);
    pot_do[i] = (millis() + TEMPO[pot_poziom]) | 1;
  }
  void tick_potworki_() {
    if (millis() - start_ms >= CZASY[pot_czas] * 1000u) {
      przegrana = true;  // koniec czasu
      // punkty w przeliczeniu na 30 s, żeby dłuższa gra nie dawała przewagi
      wyniki.dodaj(1, pot_poziom, (pot_punkty - pot_bledy) * 30 * MNOZNIK[pot_poziom] / CZASY[pot_czas], pot_punkty && !pot_bledy, 0);
      if (plansza) lv_obj_invalidate(plansza);
      return;
    }
    bool zmiana = false;
    for (int i = 0; i < 9; i++) {
      if (!pot_do[i] || (int32_t) (millis() - pot_do[i]) < 0) continue;
      pot_uciekly++;
      pot_do[i] = 0;
      nowy_potworek_(i);
      zmiana = true;
    }
    if (pot_zly >= 0 && millis() - pot_zly_ms > 350) pot_zly = -1, zmiana = true;
    if (zmiana && plansza) lv_obj_invalidate(plansza);
  }
  void klik_potworki(int i) {
    if (i < 0 || i >= 9) return;
    if (!pot_do[i]) {
      pot_bledy++;
      pot_zly = i;
      pot_zly_ms = millis();
      return;
    }
    pot_punkty++;
    pot_do[i] = 0;
    nowy_potworek_(i);
  }

  // ---- Saper ----
  static const int BOK = 7, POL = BOK * BOK;
  static constexpr uint8_t MINY[POZIOMOW] = {5, 8, 10, 13, 15};
  uint8_t saper_poziom = 1;  // Sredni = 8 bomb, jak dotąd
  int min_() const { return MINY[saper_poziom]; }
  bool saper_flaga = false, saper_pokaz = false, saper_rozlozone = false;
  uint8_t saper_miny[POL] = {}, saper_otwarte[POL] = {}, saper_flagi[POL] = {};
  int saper_ile = 0, saper_wybuch = -1;

  void start_saper() {
    saper_flaga = saper_pokaz = saper_rozlozone = false;
    saper_ile = 0;
    saper_wybuch = -1;
    memset(saper_miny, 0, sizeof(saper_miny));
    memset(saper_otwarte, 0, sizeof(saper_otwarte));
    memset(saper_flagi, 0, sizeof(saper_flagi));
  }
  // miny dopiero po pierwszym odkryciu: nigdy pod nim ani tuż obok
  void rozloz_(int start) {
    saper_rozlozone = true;
    start_ms = millis();  // czas liczony od pierwszego pola
    for (int ile = 0; ile < min_();) {
      const int i = los(POL);
      if (saper_miny[i] || (abs(i % BOK - start % BOK) <= 1 && abs(i / BOK - start / BOK) <= 1)) continue;
      saper_miny[i] = 1;
      ile++;
    }
  }
  void klik_saper(int i) {
    if (i < 0 || i >= POL || saper_otwarte[i]) return;
    if (saper_flaga) {
      saper_flagi[i] = !saper_flagi[i];
      return;
    }
    if (saper_flagi[i]) return;  // flaga chroni przed pomyłką
    if (!saper_rozlozone) rozloz_(i);
    if (saper_miny[i]) {
      saper_wybuch = i;
      wyniki.dodaj(2, saper_poziom, 0, false, 0);
      return wybuch_();
    }
    odkryj_(i);
    if (saper_ile < POL - min_()) return;
    wygrana = true;
    const uint32_t czas = millis() - start_ms;  // do 3 minut dodatkowe punkty za szybkość
    wyniki.dodaj(2, saper_poziom, BAZA[saper_poziom] + (czas < 180000 ? BAZA[saper_poziom] * (180000 - czas) / 180000 : 0), true, std::max<uint32_t>(1, czas / 100));
  }
  template<typename F> static void obok_(int i, F f) {
    const int x = i % BOK, y = i / BOK;
    for (int yy = std::max(0, y - 1); yy <= std::min(BOK - 1, y + 1); yy++)
      for (int xx = std::max(0, x - 1); xx <= std::min(BOK - 1, x + 1); xx++)
        if (yy * BOK + xx != i) f(yy * BOK + xx);
  }
  int saper_sasiedzi(int i) const {
    int n = 0;
    obok_(i, [&](int j) { n += saper_miny[j]; });
    return n;
  }
  // bez rekurencji: 49 wywołań w głąb nie mieściło się na stosie zadania ekranu
  void odkryj_(int i) {
    uint8_t kolejka[POL];
    int n = 0;
    auto dodaj = [&](int j) {
      if (saper_miny[j] || saper_otwarte[j] || saper_flagi[j]) return;
      saper_otwarte[j] = 1;
      saper_ile++;
      kolejka[n++] = j;
    };
    dodaj(i);
    for (int k = 0; k < n; k++)
      if (!saper_sasiedzi(kolejka[k])) obok_(kolejka[k], dodaj);
  }
  int saper_flagi_ile() const {
    int n = 0;
    for (uint8_t x : saper_flagi) n += x;
    return n;
  }

  // ---- Memory: powtarzanie zapalanych kolorów ----
  // Po dojściu do celu wybór: zabrać punkty albo grać dalej (premia za każdy następny kolor; pomyłka = bez punktów).
  // Trudny = jedyny poziom z v0.44. swieci: ile kroków po 200 ms pali się kolor, od szóstego koloru w ciągu "dalej".
  struct MemPoziom { uint8_t cel; uint16_t punkty; uint8_t premia, swieci, dalej; };
  static constexpr MemPoziom MEM[POZIOMOW] = {{5, 250, 25, 4, 4}, {7, 600, 60, 3, 3}, {10, 1250, 125, 3, 2}, {12, 1800, 150, 2, 1}, {15, 2500, 200, 1, 1}};
  static const int MEM_MAX = 30;
  uint8_t mem_poziom = 2;
  enum : uint8_t { M_PATRZ, M_KLIKAJ, M_WYBOR };
  uint8_t mem[MEM_MAX] = {}, mem_ile = 0, mem_poz = 0, mem_faza = M_PATRZ;
  uint8_t mem_takt = 0, mem_gas = 0;  // liczone krokami po 200 ms: przerwa między błyskami nigdy nie wypadnie
  int8_t mem_swieci = -1;
  int mem_punkty_() const { return MEM[mem_poziom].punkty + (mem_ile - MEM[mem_poziom].cel) * MEM[mem_poziom].premia; }

  void start_memory() {
    mem_ile = 0;
    mem_swieci = -1;
    runda_memory_();
  }
  void runda_memory_() {
    mem[mem_ile++] = los(4);
    mem_faza = M_PATRZ;
    mem_poz = mem_takt = 0;
    mem_gas = 4;  // chwila przerwy przed pokazem
  }
  void tick_memory_() {
    if (kui.otwarty != E_GRY) return;  // pokaz czeka na gracza
    const int8_t bylo = mem_swieci;
    if (mem_gas) {
      if (--mem_gas <= (mem_faza == M_PATRZ ? 2 : 0)) mem_swieci = -1;
    } else if (mem_faza == M_PATRZ) {
      const int swiatlo = mem_ile > 5 ? MEM[mem_poziom].dalej : MEM[mem_poziom].swieci;
      if (mem_takt == 0) mem_swieci = mem[mem_poz];
      if (mem_takt == swiatlo) mem_swieci = -1;
      if (++mem_takt > swiatlo) {
        mem_takt = 0;
        if (++mem_poz >= mem_ile) mem_faza = M_KLIKAJ, mem_poz = 0;
      }
    }
    if (bylo != mem_swieci && plansza) lv_obj_invalidate(plansza);
  }
  void klik_memory(int i) {
    if (i < 0 || i >= 4 || mem_faza != M_KLIKAJ) return;
    if (i != mem[mem_poz]) {
      mem_swieci = mem[mem_poz];  // pokaż właściwy
      przegrana = true;
      wyniki.dodaj(W_MEMORY, mem_poziom, 0, false, 0);
      if (dzwieki.graj) dzwieki.graj(dzwieki.u.glosnosc, "m:d=8,o=5,b=160:e,c");
      return;
    }
    mem_swieci = i;
    mem_gas = 2;
    if (++mem_poz < mem_ile) return;
    if (mem_ile >= MEM_MAX) return koniec_memory_();
    if (mem_ile >= MEM[mem_poziom].cel) mem_faza = M_WYBOR;
    else runda_memory_();
  }
  void koniec_memory_() {
    wygrana = true;
    wyniki.dodaj(W_MEMORY, mem_poziom, mem_punkty_(), true, 0);
    if (dzwieki.graj) dzwieki.graj(dzwieki.u.glosnosc, "w:d=16,o=6,b=160:c,e,g,8c7");
  }
  void decyzja_memory_(bool dalej) {
    if (gra != G_MEMORY || mem_faza != M_WYBOR || wygrana) return;
    if (dalej) runda_memory_();
    else koniec_memory_();
  }

  // ---- budowa ekranu ----
  uint32_t start_ms = 0;
  lv_obj_t *status = nullptr, *task = nullptr, *plansza = nullptr, *tryb = nullptr, *bomby = nullptr, *sap_poz = nullptr;
  lv_obj_t *bomba_przycisk[4] = {}, *ust[POZIOMOW] = {};

  static void przycisk_cb(lv_event_t *e) { if (gry_p) gry_p->przycisk((int) (intptr_t) lv_event_get_user_data(e)); }
  static lv_obj_t *przycisk_(lv_obj_t *r, const char *t, int p, uint32_t kolor) {
    return u_przycisk(r, t, przycisk_cb, LV_EVENT_CLICKED, p, kolor, &lv_font_montserrat_12);
  }
  static void szer_(lv_obj_t *b, int h) { lv_obj_set_size(b, lv_pct(100), h); }
  static void napis_(lv_obj_t *l, const std::string &t) {
    if (l && strcmp(TL(t.c_str()), lv_label_get_text(l)) != 0) lv_label_set_text(l, t.c_str());
  }
  static void napis_przycisku_(lv_obj_t *b, const std::string &t) {
    if (b) napis_(lv_obj_get_child(b, 0), t);
  }
  static void widac_(lv_obj_t *o, bool tak) {
    if (!o || lv_obj_has_flag(o, LV_OBJ_FLAG_HIDDEN) != tak) return;
    if (tak) lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
  }
  // plansza po lewej, zwraca kolumnę na napis i przyciski po prawej
  lv_obj_t *obok_planszy_(lv_obj_t *l, int w, int h) {
    lv_obj_t *r = u_rzad(l, h);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(r, 6, 0);
    plansza = u_pole(r, &st_pusty);
    lv_obj_set_size(plansza, w, h);
    lv_obj_add_event_cb(plansza, rysuj_cb, LV_EVENT_DRAW_MAIN, nullptr);
    lv_obj_add_event_cb(plansza, dotyk_cb, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *k = u_pole(r, &st_pusty);
    lv_obj_set_size(k, 10, h);
    lv_obj_set_flex_grow(k, 1);
    lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(k, 4, 0);
    status = u_napis(k, "", &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_set_width(status, lv_pct(100));
    lv_label_set_long_mode(status, LV_LABEL_LONG_WRAP);
    return k;
  }

  void buduj_bomba(lv_obj_t *l) {
    status = u_napis(l, "", &lv_font_montserrat_16, 0xFFFFFF);
    lv_obj_t *r = u_rzad(l, 32);
    lv_obj_set_style_pad_column(r, 3, 0);
    for (int i = 0; i < POZIOMOW; i++) {
      ust[i] = przycisk_(r, i == 3 ? TL("Ekstrem.") : POZIOM[i].nazwa, P_POZIOM0 + i, 0x37474F);
      lv_obj_set_style_pad_hor(ust[i], 2, 0);
      static const uint8_t SZER[POZIOMOW] = {38, 42, 45, 56, 72};
      lv_obj_set_width(ust[i], 10);
      lv_obj_set_flex_grow(ust[i], SZER[i]);
    }
    task = u_opis(l, "", 0xFFD166);
    lv_obj_set_style_text_font(task, &lv_font_montserrat_14, 0);
    r = u_rzad(l, 48);
    static const uint32_t K[4] = {0xB23A3A, 0x1E88E5, 0xC9A000, 0x2E7D32};
    for (int i = 0; i < 4; i++) {
      bomba_przycisk[i] = przycisk_(r, "", P_BOMBA0 + i, K[i]);
      lv_obj_set_size(bomba_przycisk[i], 10, 46);
      lv_obj_set_flex_grow(bomba_przycisk[i], 1);
    }
    r = u_rzad(l, 32);
    lv_obj_t *b = u_przycisk(r, "Wybierz gre", akcja_cb, LV_EVENT_CLICKED, A_GRA_WYBOR, 0x1E88E5, &lv_font_montserrat_12);
    lv_obj_set_flex_grow(b, 1);
    lv_obj_set_flex_grow(przycisk_(r, TL("Od nowa"), P_NOWA, 0x2E7D32), 1);
  }
  void buduj_potworki(lv_obj_t *l) {
    lv_obj_t *k = obok_planszy_(l, 186, 189);
    lv_obj_set_style_text_font(status, &lv_font_montserrat_12, 0);
    for (int i = 0; i < 3; i++) szer_(ust[i] = przycisk_(k, "", P_POTWORKI + i, 0x37474F), 22);
    szer_(przycisk_(k, TL("Od nowa"), P_NOWA, 0x2E7D32), 22);
    szer_(u_przycisk(k, "Wybierz gre", akcja_cb, LV_EVENT_CLICKED, A_GRA_WYBOR, 0x1E88E5, &lv_font_montserrat_12), 22);
  }
  void buduj_saper(lv_obj_t *l) {
    lv_obj_t *k = obok_planszy_(l, 196, 189);
    szer_(bomby = przycisk_(k, TL("Pokaz bomby"), P_BOMBY, 0xB23A3A), 30);
    szer_(tryb = przycisk_(k, "", P_TRYB, 0x37474F), 34);
    szer_(sap_poz = przycisk_(k, "", P_SAPER, 0x37474F), 28);
    szer_(przycisk_(k, TL("Od nowa"), P_NOWA, 0x2E7D32), 28);
    szer_(u_przycisk(k, "Wybierz gre", akcja_cb, LV_EVENT_CLICKED, A_GRA_WYBOR, 0x1E88E5, &lv_font_montserrat_12), 28);
  }

  void buduj_memory(lv_obj_t *l) {
    lv_obj_t *k = obok_planszy_(l, 186, 189);
    szer_(ust[0] = przycisk_(k, "", P_MEM_KONIEC, 0xC9A000), 34);
    szer_(ust[1] = przycisk_(k, TL("Gram dalej"), P_MEM_DALEJ, 0xB23A3A), 34);
    szer_(ust[2] = przycisk_(k, "", P_MEMORY, 0x37474F), 26);
    szer_(przycisk_(k, TL("Od nowa"), P_NOWA, 0x2E7D32), 26);
    szer_(u_przycisk(k, "Wybierz gre", akcja_cb, LV_EVENT_CLICKED, A_GRA_WYBOR, 0x1E88E5, &lv_font_montserrat_12), 26);
  }

  // "+150 pkt, rekord!" po zakończonej grze
  static std::string nagroda_(const char *przed) {
    const auto &o = wyniki.ost;
    if (!o.punkty) return "";
    std::string t = przed + esphome::str_sprintf("+%d pkt", o.punkty);
    if (o.rekord) t += TL(", rekord!");
    return t;
  }
  static std::string sek_(uint32_t dz) { return esphome::str_sprintf("%u,%u", (unsigned) (dz / 10), (unsigned) (dz % 10)); }
  // po Bombie: zapas czasu i tempo każdego zadania
  std::string podsumowanie_() const {
    const Poziom &p = POZIOM[poziom];
    const uint32_t czas = std::min<uint32_t>(koniec_ms - start_ms, p.sek * 1000u), zapas = p.sek * 10u - czas / 100;
    std::string t = zapas ? TL("Do wybuchu zostalo ") + sek_(zapas) + " s" : std::string(TL("Koniec czasu"));
    if (przegrana) t += esphome::str_sprintf("\nWykonane zadania: %d z %d", bomba_nr, p.zadan);
    if (przegrana && bomba_typ == 3) t += "  (" + dzialanie_txt_() + esphome::str_sprintf(" = %d)", mat_wynik_());
    if (!bomba_nr) return t;
    int min = 0, max = 0;
    t += TL("\nEtapy: ");
    for (int i = 0; i < bomba_nr; i++) {
      if (etapy[i] < etapy[min]) min = i;
      if (etapy[i] > etapy[max]) max = i;
      t += (!i ? "" : i == (p.zadan > 10 ? 7 : 5) ? "\n" : "  ") + sek_(etapy[i]);  // 10 i 15 zadań w dwóch wierszach
    }
    t += " s";
    if (bomba_nr > 1) t += esphome::str_sprintf("\nNajszybszy: %d.  Najwolniejszy: %d.", min + 1, max + 1);
    if (wyniki.ost.najszybciej) t += TL("\nTwoj najlepszy czas: ") + sek_(czas / 100) + " s!";
    return t;
  }

  // ---- odświeżanie: napis zmienia się tylko wtedy, gdy jest inny ----
  void odswiez_bomba() {
    const Poziom &p = POZIOM[poziom];
    const int zostalo = std::max(0, (int) p.sek - (int) ((millis() - start_ms) / 1000));
    if (wygrana || przegrana) {
      napis_(status, (wygrana ? TL("Rozbrojeno!") : TL("Bomba!")) + nagroda_("   "));
      widac_(lv_obj_get_parent(bomba_przycisk[0]), false);
      return napis_(task, podsumowanie_());
    }
    napis_(status, esphome::str_sprintf("Bomba: %d s", zostalo));
    widac_(lv_obj_get_parent(bomba_przycisk[0]), true);
    for (int i = 0; i < POZIOMOW; i++) {
      const lv_color_t c = barwa(i == poziom ? 0x1E88E5 : 0x37474F);
      if (ust[i] && !lv_color_eq(lv_obj_get_style_bg_color(ust[i], LV_PART_MAIN), c)) lv_obj_set_style_bg_color(ust[i], c, 0);
    }
    static const char *const N[3][4] = {{"Czerwony", "Niebieski", "Zolty", ""}, {"1", "2", "3", "4"}, {"A", "B", "C", ""}};
    for (int i = 0; i < 4; i++) {
      napis_przycisku_(bomba_przycisk[i], bomba_typ == 3 ? std::to_string(mat_odp[i]) : std::string(N[bomba_typ][i]));
      widac_(bomba_przycisk[i], i < 3 || bomba_typ == 1 || bomba_typ == 3);
    }
    std::string t = esphome::str_sprintf("Zadanie %d z %d: ", bomba_nr + 1, p.zadan);
    if (bomba_typ == 0) t += std::string(TL("przetnij ")) + TL(N[0][bomba_kod[0]]);
    else if (bomba_typ == 3) t += TL("ile to ") + dzialanie_txt_() + "?";
    else {
      t += TL("naciskaj");
      for (int i = 0; i < (bomba_typ == 1 ? 4 : 3); i++) t += std::string(" ") + N[bomba_typ][bomba_kod[i]];
    }
    napis_(task, t);
  }
  void odswiez_potworki() {
    if (przegrana) napis_(status, esphome::str_sprintf("Trafione: %d\nBledy: %d\nUciekly: %d", pot_punkty, pot_bledy, pot_uciekly) + nagroda_("\n"));
    else napis_(status, esphome::str_sprintf("Trafione: %d\nBledy: %d\nCzas: %d s", pot_punkty, pot_bledy,
                                             std::max(0, (int) CZASY[pot_czas] - (int) ((millis() - start_ms) / 1000))));
    napis_przycisku_(ust[0], POZIOM[pot_poziom].nazwa);
    napis_przycisku_(ust[1], esphome::str_sprintf("Naraz: %d", pot_ile));
    napis_przycisku_(ust[2], esphome::str_sprintf("Czas: %d s", CZASY[pot_czas]));
  }
  void odswiez_saper() {
    if (wygrana) napis_(status, TL("Saper: wygrana!") + nagroda_("\n"));
    else if (przegrana) napis_(status, TL("Saper: Bomba!"));
    else napis_(status, esphome::str_sprintf("Bomby: %d", min_() - saper_flagi_ile()));
    napis_przycisku_(sap_poz, POZIOM[saper_poziom].nazwa);
    widac_(bomby, przegrana);
    napis_przycisku_(bomby, saper_pokaz ? TL("Ukryj bomby") : TL("Pokaz bomby"));
    widac_(tryb, !przegrana && !wygrana);
    napis_przycisku_(tryb, saper_flaga ? TL("Tryb: flaga") : TL("Tryb: odkryj"));
  }

  void odswiez_memory() {
    static const char *const K[4] = {"czerwony", "niebieski", "zielony", "zolty"};
    const int cel = MEM[mem_poziom].cel;
    const std::string z = mem_ile <= cel ? esphome::str_sprintf(" z %d", cel) : std::string();
    const bool wybor = mem_faza == M_WYBOR && !wygrana;
    if (wygrana) napis_(status, TL("Brawo!") + nagroda_("\n"));
    else if (przegrana) napis_(status, esphome::str_sprintf("Pomylka!\nByl %s.\nUdane: %d", TL(K[mem[mem_poz]]), mem_ile - 1));
    else if (wybor) napis_(status, esphome::str_sprintf("Udalo sie: %d!\nCo robisz?", mem_ile));
    else if (mem_faza == M_PATRZ) napis_(status, esphome::str_sprintf("Runda %d%s\nPatrz...", mem_ile, z.c_str()));
    else napis_(status, esphome::str_sprintf("Runda %d%s\nTwoja kolej:\n%d z %d", mem_ile, z.c_str(), mem_poz, mem_ile));
    napis_przycisku_(ust[0], esphome::str_sprintf("Biore %d", mem_punkty_()));
    widac_(ust[0], wybor);
    widac_(ust[1], wybor);
    napis_przycisku_(ust[2], POZIOM[mem_poziom].nazwa);
    widac_(ust[2], !wybor);  // przy wyborze nie ma na niego miejsca
  }

  // ---- ranking i moje wyniki ----
  struct Wiersz { char nazwa[16]; Wynik w; uint16_t naj[GIER][POZIOMOW]; uint32_t grane; };  // grane: bity gier i poziomów
  int8_t rank_gra = -1, rank_poziom = -1;  // -1 = wszystkie
  bool rank_moje = false;
  uint8_t rank_ile = 0;
  uint32_t rank_pyt = 0;
  Wiersz rank[10] = {};  // na ekranie mieści się 6 pierwszych
  uint16_t rank_seria = 0;

  void licz_ranking_() {
    GraczDane d;
    rank_ile = 0;
    rank_seria = 0;
    wyniki.nowe = false;
    if (pogoda::pokaz) {  // pokaz.h: zmyślona tabela, prawdziwe wyniki zostają
      static const struct { const char *n; uint16_t p, czas, wyg, gry; uint8_t poz; } P[5] = {
          {"Ola", 4210, 118, 31, 44, 12}, {"Tomek", 3980, 126, 27, 41, 11}, {"Zosia", 2650, 150, 19, 35, 8}, {"Babcia", 1840, 212, 12, 20, 6}, {"Bociek", 900, 95, 3, 30, 3}};
      rank_gra = rank_poziom = -1, rank_moje = false;
      for (const auto &x : P) {
        Wiersz &r = rank[rank_ile++];
        r = {};
        strncpy(r.nazwa, x.n, sizeof(r.nazwa) - 1);
        r.w.punkty = x.p, r.w.czas = x.czas, r.w.wygrane = x.wyg, r.w.gry = x.gry, r.grane = (1u << x.poz) - 1;
      }
      return;
    }
    if (rank_moje && !wyniki.kto()[0]) rank_moje = false;
    // punkty = suma najlepszych wyników z każdej gry i każdego poziomu; bez żadnej partii jest tam 0
    auto wpisz = [&](const char *n, const GraczDane &d, int g, int p) {
      int i = 0;
      while (i < rank_ile && !Wyniki::ta_sama(rank[i].nazwa, n)) i++;  // ta sama osoba na innym module
      if (i == sizeof(rank) / sizeof(rank[0])) return;
      Wiersz &r = rank[i];
      if (i == rank_ile) {
        rank_ile++;
        r = {};
        strncpy(r.nazwa, n, sizeof(r.nazwa) - 1);
      }
      Wyniki::dolicz(r.w, Wyniki::suma(d, g, p));
      for (int a = 0; a < GIER; a++)
        for (int b = 0; b < POZIOMOW; b++) {
          if (!Wyniki::liczy(g, p, a, b)) continue;
          r.naj[a][b] = std::max(r.naj[a][b], d.pole(a, b).rekord);
          if (d.pole(a, b).gry) r.grane |= 1u << (a * POZIOMOW + b);
        }
    };
    auto podlicz = [&] {
      for (int i = 0; i < rank_ile; i++) {
        rank[i].w.punkty = 0;
        for (auto &g : rank[i].naj)
          for (uint16_t v : g) rank[i].w.punkty += v;
      }
    };
    if (rank_moje) {  // wiersze: poziomy jednej gry albo wszystkie gry
      auto tabela = [&](GraczDane d) {
        if (rank_gra >= 0)
          for (int p = 0; p < POZIOMOW; p++) wpisz(POZIOM[p].nazwa, d, rank_gra, p);
        else
          for (int g = 0; g < GIER; g++) wpisz(NAZWY[g], d, g, rank_poziom);
        for (int g = 0; g < GIER; g++)
          if (rank_gra < 0 || g == rank_gra) rank_seria = std::max(rank_seria, d.ser_max(g));
      };
      wyniki.dane(wyniki.gracz, d);
      tabela(d);
      wyniki.dla_obcych([&](const char *n, const GraczDane &o) {
        if (Wyniki::ta_sama(n, wyniki.kto())) tabela(o);
      });
      return podlicz();
    }
    // kto grał w cokolwiek, jest w każdym rankingu, najwyżej z zerem
    for (int i = 0; i < GRACZY; i++) {
      if (!wyniki.imie || !wyniki.imie(i)[0]) continue;
      wyniki.dane(i, d);
      if (Wyniki::suma(d, -1, -1).gry) wpisz(wyniki.imie(i), d, rank_gra, rank_poziom);
    }
    wyniki.dla_obcych([&](const char *n, const GraczDane &o) { wpisz(n, o, rank_gra, rank_poziom); });
    podlicz();
    bool ktos = false;
    for (int i = 0; i < rank_ile; i++) ktos |= rank[i].grane != 0;
    if (!ktos) rank_ile = 0;
    std::sort(rank, rank + rank_ile, [](const Wiersz &a, const Wiersz &b) {
      if (a.w.punkty != b.w.punkty) return a.w.punkty > b.w.punkty;
      const int x = __builtin_popcount(a.grane), y = __builtin_popcount(b.grane);
      return x != y ? x > y : strcasecmp(a.nazwa, b.nazwa) < 0;
    });
  }
  void buduj_ranking(lv_obj_t *l) {
    lv_obj_t *r = u_rzad(l, 32);
    for (int i = 0; i < 3; i++) {
      ust[i] = przycisk_(r, "", P_R_GRA + i, i == 2 ? 0x6A4FB3 : 0x37474F);
      lv_obj_set_width(ust[i], 10);
      lv_obj_set_flex_grow(ust[i], 1);
    }
    plansza = u_pole(l, &st_pusty);
    lv_obj_set_size(plansza, lv_pct(100), 120);
    lv_obj_add_event_cb(plansza, rysuj_cb, LV_EVENT_DRAW_MAIN, nullptr);
    u_przycisk_szer(l, "Wybierz gre", LV_EVENT_CLICKED, A_GRA_WYBOR, 0x1E88E5);
    napisy_ranking_();
  }
  void napisy_ranking_() {
    napis_przycisku_(ust[0], rank_gra < 0 ? TL("Wszystkie gry") : NAZWY[rank_gra]);
    napis_przycisku_(ust[1], rank_moje && rank_gra >= 0 ? "-" : rank_poziom < 0 ? TL("Kazdy poziom") : POZIOM[rank_poziom].nazwa);
    napis_przycisku_(ust[2], rank_moje ? "Ranking" : TL("Moje wyniki"));
    widac_(ust[2], wyniki.kto()[0]);
  }
  static void tekst_(lv_layer_t *l, int x, int y, int w, const char *t, uint32_t kolor, lv_text_align_t kier) {
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = TL(t);
    d.text_local = 1;  // kopia: napis znika, zanim LVGL skończy rysować
    d.font = &lv_font_montserrat_12;
    d.color = lv_color_hex(kolor);
    d.align = kier;
    const lv_area_t a = {x, y, x + w - 1, y + lv_font_get_line_height(d.font) - 1};
    lv_draw_label(l, &d, &a);
  }
  void rysuj_ranking_(lv_layer_t *l, const lv_area_t &a) const {
    const int w = lv_area_get_width(&a), x = a.x1;
    // kolumny w procentach szerokości, wyrównane do prawej
    const int k[5] = {0, w * 52 / 100, w * 68 / 100, w * 84 / 100, w};
    auto wiersz = [&](int y, const std::string &n, const std::string &p, const std::string &r, const std::string &c, const std::string &g, uint32_t kol) {
      tekst_(l, x + 4, y, w * 36 / 100, n.c_str(), kol, LV_TEXT_ALIGN_LEFT);
      const std::string *const t[4] = {&p, &r, &c, &g};
      for (int i = 0; i < 4; i++) tekst_(l, x + (i ? k[i] : w * 34 / 100), y, k[i + 1] - (i ? k[i] : w * 34 / 100) - 3, t[i]->c_str(), kol, LV_TEXT_ALIGN_RIGHT);
    };
    if (!rank_ile) return tekst_(l, x + 4, a.y1 + 8, w - 8, wyniki.kto()[0] ? TL("Nikt jeszcze nie skonczyl takiej gry") : TL("Zaloguj sie i zagraj, zeby byc w rankingu"), 0xC8D0D8, LV_TEXT_ALIGN_LEFT);
    wiersz(a.y1, rank_moje ? wyniki.kto() : TL("Gracz"), TL("Punkty"), TL("Poz."), TL("Czas"), TL("Wygr."), 0x8FD3FF);
    std::string t = rank_moje ? esphome::str_sprintf("Najdluzsza seria wygranych: %d", rank_seria) : std::string();
    if (wyniki.modulow() > 1) t += esphome::str_sprintf("%sModuly razem: %d", rank_moje ? ".  " : "", wyniki.modulow());
    static const uint32_t MEDAL[3] = {0xFFD166, 0xCFD8DC, 0xE0A070};
    const int ile = std::min<int>(rank_ile, 6);
    const bool stopka = ile < 6 && !t.empty();
    // odstęp z wysokości pola, nie w pikselach: duże ekrany mają czcionkę dwa razy większą
    const int h = std::min<int>(lv_area_get_height(&a) / (ile + 1 + stopka), lv_font_get_line_height(&lv_font_montserrat_12) * 3 / 2);
    // z ilu gier i poziomów składa się jeden wiersz
    for (int i = 0; i < ile; i++) {
      const int pol = !rank_moje ? Wyniki::pol(rank_gra, rank_poziom) : rank_gra >= 0 || rank_poziom >= 0 ? 1 : Wyniki::pol(i, -1);  // moje: wiersz = gra
      const Wynik &r = rank[i].w;
      const std::string n = rank_moje ? std::string(rank[i].nazwa) : esphome::str_sprintf("%d. %s", i + 1, rank[i].nazwa);
      wiersz(a.y1 + (i + 1) * h, n, std::to_string((unsigned) r.punkty), esphome::str_sprintf("%d/%d", __builtin_popcount(rank[i].grane), pol), r.czas ? sek_(r.czas) : "-",
             r.gry > 99 ? esphome::str_sprintf("%d%%", r.wygrane * 100 / r.gry) : esphome::str_sprintf("%d/%d", r.wygrane, r.gry), !rank_moje && i < 3 ? MEDAL[i] : 0xFFFFFF);
    }
    if (stopka) tekst_(l, x + 4, a.y1 + (ile + 1) * h, w - 8, t.c_str(), 0xC8D0D8, LV_TEXT_ALIGN_LEFT);
  }

  // ---- plansza ----
  int bok_() const { return gra == G_SAPER ? BOK : gra == G_MEMORY ? 2 : 3; }
  static void dotyk_cb(lv_event_t *e) {
    lv_indev_t *d = lv_indev_active();
    lv_obj_t *o = lv_event_get_target_obj(e);
    if (!d || !gry_p) return;
    lv_point_t p;
    lv_indev_get_point(d, &p);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int n = gry_p->bok_(), x = (p.x - a.x1) * n / lv_area_get_width(&a), y = (p.y - a.y1) * n / lv_area_get_height(&a);
    if (p.x >= a.x1 && p.y >= a.y1 && x < n && y < n) gry_p->pole(y * n + x);
  }
  static void prost_(lv_layer_t *l, int x, int y, int w, int h, uint32_t kolor, int r) {
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color = lv_color_hex(kolor);
    d.radius = r;
    const lv_area_t a = {x, y, x + w - 1, y + h - 1};
    lv_draw_rect(l, &d, &a);
  }
  static void bomba_(lv_layer_t *l, int sx, int sy, int r) {
    prost_(l, sx - r / 4, sy - r * 5 / 4, r / 2 + 1, r / 2, 0x111111, 0);             // szyjka
    prost_(l, sx, sy - r * 7 / 4, r * 3 / 4, r / 2, 0xFF9800, LV_RADIUS_CIRCLE);      // iskra
    prost_(l, sx - r, sy - r, 2 * r, 2 * r, 0x111111, LV_RADIUS_CIRCLE);
    prost_(l, sx - r * 5 / 8, sy - r * 5 / 8, r / 2, r / 2, 0xFFFFFF, LV_RADIUS_CIRCLE);  // odblask
  }
  static void potworek_(lv_layer_t *l, int sx, int sy, int r) {
    prost_(l, sx - r, sy - r, 2 * r, 2 * r, 0x8BC34A, r * 3 / 4);
    for (int s = -1; s <= 1; s += 2) {
      prost_(l, sx + s * r / 2 - r / 4, sy - r / 2, r / 2, r / 2, 0xFFFFFF, LV_RADIUS_CIRCLE);
      prost_(l, sx + s * r / 2 - r / 8, sy - r * 3 / 8, r / 4, r / 4, 0x111111, LV_RADIUS_CIRCLE);
    }
    prost_(l, sx - r / 2, sy + r / 4, r, r / 4, 0x33691E, LV_RADIUS_CIRCLE);
  }
  static void rysuj_cb(lv_event_t *e) {
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    if (gry_p) gry_p->rysuj_(lv_event_get_layer(e), a);
  }
  void rysuj_(lv_layer_t *l, const lv_area_t &a) {
    if (gra == G_RANKING) return rysuj_ranking_(l, a);
    const int n = bok_(), w = lv_area_get_width(&a), h = lv_area_get_height(&a);
    for (int i = 0; i < n * n; i++) {
      const int x = a.x1 + i % n * w / n, y = a.y1 + i / n * h / n;
      const int pw = (i % n + 1) * w / n - i % n * w / n - 2, ph = (i / n + 1) * h / n - i / n * h / n - 2;
      const int sx = x + pw / 2, sy = y + ph / 2, r = std::min(pw, ph);
      if (gra == G_POTWORKI) {
        prost_(l, x, y, pw, ph, i == pot_zly ? 0xB23A3A : 0x2E4A34, r / 8);
        if (pot_do[i] && !przegrana) potworek_(l, sx, sy, r * 3 / 8);
        continue;
      }
      if (gra == G_MEMORY) {
        static const uint32_t K[4][2] = {{0x5A1A1A, 0xFF4B4B}, {0x123A63, 0x4DA6FF}, {0x1B4720, 0x55E065}, {0x5C4A00, 0xFFE03A}};
        prost_(l, x + 2, y + 2, pw - 2, ph - 2, K[i][i == mem_swieci], r / 6);
        if (i == mem_swieci) prost_(l, sx - r / 6, sy - r / 6, r / 3, r / 3, 0xFFFFFF, LV_RADIUS_CIRCLE);
        continue;
      }
      const bool mina = saper_miny[i] && ((przegrana && (i == saper_wybuch || saper_pokaz)) || wygrana);
      prost_(l, x, y, pw, ph, i == saper_wybuch ? 0xE53935 : mina ? 0x9AA5B1 : saper_otwarte[i] ? 0x141B22 : 0x455A64, r / 8);
      if (mina) bomba_(l, sx, sy + r / 12, r / 4);
      else if (saper_flagi[i]) {
        prost_(l, sx - r / 6, sy - r / 3, r / 12 + 1, r * 2 / 3, 0xFFFFFF, 0);
        prost_(l, sx - r / 6 + r / 12 + 1, sy - r / 3, r / 3, r / 4, 0xFF5252, 0);
      } else if (saper_otwarte[i]) {
        static const char *const C[9] = {"", "1", "2", "3", "4", "5", "6", "7", "8"};
        static const uint32_t K[9] = {0, 0x64B5F6, 0x81C784, 0xFF8A80, 0xCE93D8, 0xFFD166, 0x4DD0E1, 0xFFFFFF, 0xB0BEC5};
        const int s = saper_sasiedzi(i);
        if (!s) continue;
        lv_draw_label_dsc_t d;
        lv_draw_label_dsc_init(&d);
        d.text = C[s];
        d.text_static = 1;
        d.font = &lv_font_montserrat_14;
        d.color = lv_color_hex(K[s]);
        d.align = LV_TEXT_ALIGN_CENTER;
        const int wys = lv_font_get_line_height(d.font);
        const lv_area_t t = {x, sy - wys / 2, x + pw - 1, sy - wys / 2 + wys - 1};
        lv_draw_label(l, &d, &t);
      }
    }
  }
};

inline std::unique_ptr<Gry> gry_p;

// v0.42: pamięć gry tylko wtedy, gdy ktoś gra (Ustawienia -> RAM). Rozpoczęta gra czeka 10 minut,
// a skończona minutę (logowanie, żeby zapisać wynik). Wybrane poziomy zostają.
class GryPamiec {
 public:
  void start(Gra g) {
    if (wez_()) gry_p->start(g);
  }
  void buduj(lv_obj_t *l) {
    if (wez_()) gry_p->buduj(l);
    else u_opis(l, "Za malo wolnej pamieci na gre. Sprobuj za chwile.");
  }
  void odswiez() {
    if (gry_p) gry_p->odswiez();
  }
  void tick() {
    if (!gry_p) return;
    gry_p->tick();
    if (kui.otwarty == E_GRY) widac_ = millis();
    const bool trwa = gry_p->gra != G_BRAK && gry_p->gra != G_RANKING && !gry_p->wygrana && !gry_p->przegrana;
    if (millis() - widac_ < (trwa ? 600000u : 60000u) || !pogoda::oszcz.ma(pogoda::O_GRY)) return;
    poziomy_[0] = gry_p->poziom, poziomy_[1] = gry_p->saper_poziom, poziomy_[2] = gry_p->pot_poziom, poziomy_[3] = gry_p->mem_poziom;
    gry_p.reset();
  }

 private:
  uint32_t widac_ = 0;
  uint8_t poziomy_[4] = {0, 1, 1, 2};
  bool wez_() {
    widac_ = millis();
    if (gry_p) return true;
    gry_p.reset(new (std::nothrow) Gry);
    if (gry_p) gry_p->poziom = poziomy_[0], gry_p->saper_poziom = poziomy_[1], gry_p->pot_poziom = poziomy_[2], gry_p->mem_poziom = poziomy_[3];
    return gry_p != nullptr;
  }
};
inline GryPamiec gry;

}  // namespace kolaj
