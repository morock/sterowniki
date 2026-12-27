#pragma once
// =====================================================================
//  Pokaz (v0.66): Ustawienia -> Ekran -> Pokaz. Moduł sam przechodzi po najciekawszych ekranach i opisuje je na pasku u dołu.
//
//  To prawdziwe ekrany, nie kopie. Przezroczysta zasłona zjada dotknięcia: pierwsze kończy pokaz, więc nic się nie kliknie.
//  Pokaz niczym nie steruje i niczego nie zapisuje: motyw zmienia tylko na chwilę, zamiast domowników, klawiszy
//  i wyników gier są zmyślone, a wykres bez danych dostaje przykładowe (napis "przyklad").
//  Obrazki trybu awaryjnego są tylko tam, gdzie generator dołączył pokaz_obrazy.h (moduł przenośny ze strony).
// =====================================================================
#include "ekrany.h"
#if __has_include("pokaz_obrazy.h")
#include "pokaz_obrazy.h"
#define POKAZ_OBRAZY
#endif

namespace kolaj {

class Pokaz {
 public:
  // podłącza kociol.yaml
  void (*ekran)(int nr) = nullptr;   // ekran podrzędny
  void (*glowny)() = nullptr;
  void (*wykres)() = nullptr;        // wykres czujnika z 7 dni
  void (*motyw)() = nullptr;         // przemalowanie na pogoda::motyw_pokaz
  bool trwa() const { return tlo_ != nullptr; }
  bool proba = false;                // emulator: Pokaz rusza sam

  void start(bool w_kolko, uint32_t ms) {
    if (tlo_ || !ekran || !glowny || !wykres || !motyw) return;
    if (auto *d = lv_indev_active()) lv_indev_wait_release(d);
    kolko_ = w_kolko;
    motyw_ = pogoda::motyw;
    domownicy.wyloguj();
    pogoda::pokaz = true;
    tlo_ = u_pole(lv_layer_top(), &st_pusty);
    lv_obj_set_pos(tlo_, 0, 0);
    lv_obj_set_size(tlo_, lv_pct(100), lv_pct(100));
    lv_obj_remove_flag(tlo_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(tlo_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(tlo_, [](lv_event_t *e) { ((Pokaz *) lv_event_get_user_data(e))->dotkniety_ = true; }, LV_EVENT_PRESSED, this);
    dotkniety_ = false;
    nr_ = -1;
    dalej_(ms);
  }
  // co 200 ms; przerwij = budzik, okno na wierzchu, zgaszony ekran; bateria = jeden przebieg
  void tick(uint32_t ms, bool przerwij, bool bateria) {
    if (!tlo_) return;
    if (dotkniety_ || przerwij) return koniec_();
    lv_display_trigger_activity(nullptr);  // bez przygaszania i powrotu na ekran główny
    if (lv_obj_get_index(tlo_) != (int32_t) lv_obj_get_child_count(lv_layer_top()) - 1) lv_obj_move_foreground(tlo_);
    const uint32_t minelo = ms - od_, czas = kroki_()[nr_].sek * 1000u;
    if (minelo >= czas) {
      if (nr_ + 1 >= ILE && (!kolko_ || bateria)) return koniec_();
      return dalej_(ms);
    }
    if (pasek_) lv_obj_set_width(pasek_, lv_pct(std::max<int>(1, minelo * 100 / czas)));
    if (pogoda::pokaz_przyklad != przyklad_) podpis_();
  }

 private:
  enum Rodzaj : uint8_t { GLOWNY, EKRAN, WYKRES, RANKING, MOTYW, OBRAZ, KONIEC };
  struct Krok {
    Rodzaj co;
    uint8_t nr, sek;
    const char *t;
  };
#ifdef POKAZ_OBRAZY
  static constexpr int ILE = 17;
#else
  static constexpr int ILE = 14;
#endif
  static const Krok *kroki_() {
    static const Krok K[ILE] = {
        {GLOWNY, 0, 8, "Czesc, jestem Bociek! Pokaze Ci, co umiem. Dotknij ekranu, zeby skonczyc."},
        {EKRAN, E_POGODA, 8, "Pogoda na dzis i nastepne dni, bez zakladania konta."},
        {WYKRES, 0, 8, "Podlacz czujnik, a narysuje wykres temperatury, nawet z 30 dni."},
        {MOTYW, 3, 3, "Kolory wybierasz sam. Motyw: "},
        {MOTYW, 7, 3, "Kolory wybierasz sam. Motyw: "},
        {MOTYW, 1, 3, "Kolory wybierasz sam. Motyw: "},
        {MOTYW, 10, 3, "Kolory wybierasz sam. Motyw: "},
        {EKRAN, E_DOM, 5, "Kazdy domownik ma swoj PIN..."},
        {EKRAN, E_PANEL, 7, "...i swoje klawisze: swiatlo, rolety, muzyka z Home Assistanta."},
        {EKRAN, E_GRY, 6, "Na nude: cztery gry na pieciu poziomach."},
        {RANKING, E_GRY, 7, "Ranking calego domu, takze z innych modulow."},
        {EKRAN, E_BATWYKRES, 7, "Pilnuje baterii i licze, na ile jeszcze wystarczy."},
        {EKRAN, E_SIECWYK, 8, "Pamietam zasieg Wi-Fi z tygodnia i radze, gdzie mnie postawic."},
#ifdef POKAZ_OBRAZY
        {OBRAZ, 0, 6, "Nawet gdy aktualizacja sie przerwie, sam sie naprawie."},
        {OBRAZ, 1, 6, "Tryb awaryjny polaczy sie z Wi-Fi bez komputera."},
        {OBRAZ, 2, 6, "I powie, co sie stalo. To obrazki - teraz wszystko dziala!"},
#endif
        {KONIEC, 0, 9, "Dotknij ekranu, zeby zaczac."},
    };
    return K;
  }

  void dalej_(uint32_t ms) {
    const Rodzaj byl = nr_ < 0 ? KONIEC : kroki_()[nr_].co;
    nr_ = (nr_ + 1) % ILE;
    if (kroki_()[nr_].nr == E_POGODA && kroki_()[nr_].co == EKRAN && !internet.jest()) nr_++;  // bez internetu byłby pusty
    const Krok &k = kroki_()[nr_];
    od_ = ms;
    pogoda::pokaz_przyklad = false;
    if (byl == MOTYW && k.co != MOTYW) maluj_(-1);
    lv_obj_clean(tlo_);
    pasek_ = opis_ = belka_ = nullptr;
    lv_obj_set_style_bg_opa(tlo_, LV_OPA_TRANSP, 0);
    switch (k.co) {
      case GLOWNY: glowny(); break;
      case WYKRES: wykres(); break;
      case RANKING: gry.start(G_RANKING); ekran(E_GRY); break;
      case MOTYW:
        if (byl != MOTYW) glowny();
        maluj_((motyw_ + k.nr) % pogoda::MOTYWOW);
        break;
      case EKRAN:
        if (k.nr == E_GRY) gry.start(G_BRAK);
        ekran(k.nr);
        break;
#ifdef POKAZ_OBRAZY
      case OBRAZ: {
        if (byl != OBRAZ) glowny();  // zwalnia pamięć poprzedniego ekranu
        obraz_(k.nr, 0, 0);
        break;
      }
#endif
      default: {
        glowny();
        lv_obj_set_style_bg_color(tlo_, pogoda::barwa(0x0E1217), 0);
        lv_obj_set_style_bg_opa(tlo_, LV_OPA_COVER, 0);
#ifdef POKAZ_OBRAZY
        constexpr bool LOGO = true;
        obraz_(3, 116, 6);
#else
        constexpr bool LOGO = false;
#endif
        static const struct { const char *t; int y; const lv_font_t *f; uint32_t k; } N[4] = {
            {"Bociek", 98, &lv_font_montserrat_20, 0xFFFFFF}, {"Twoj dom pod dobrym skrzydlem", 124, &lv_font_montserrat_16, 0xFFD166},
            {"Program i instrukcje za darmo:", 152, &lv_font_montserrat_12, 0xC8D0D8}, {"morock.github.io/sterowniki", 168, &lv_font_montserrat_16, 0x8AB4F8}};
        for (const auto &x : N) {
          lv_obj_t *l = u_napis_xy(tlo_, 0, x.y - (LOGO ? 0 : 40), TL(x.t), x.f, x.k);
          lv_obj_set_width(l, lv_pct(100));
          lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        }
      }
    }
    belka_ = u_pole(tlo_, &st_karta);
    lv_obj_set_pos(belka_, 0, 192);
    lv_obj_set_size(belka_, 320, 48);
    lv_obj_set_style_radius(belka_, 0, 0);
    lv_obj_remove_flag(belka_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(belka_, LV_OBJ_FLAG_SCROLLABLE);
    opis_ = u_napis(belka_, "", &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_set_width(opis_, lv_pct(100));
    lv_label_set_long_mode(opis_, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(opis_, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(opis_, LV_ALIGN_CENTER, 0, -2);
    pasek_ = u_pole(tlo_, &st_pusty);
    lv_obj_set_pos(pasek_, 0, 237);
    lv_obj_set_size(pasek_, lv_pct(1), 3);
    lv_obj_set_style_radius(pasek_, 0, 0);
    lv_obj_set_style_bg_opa(pasek_, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(pasek_, pogoda::barwa(0x1E88E5), 0);
    lv_obj_remove_flag(pasek_, LV_OBJ_FLAG_CLICKABLE);
    podpis_();
  }
#ifdef POKAZ_OBRAZY
  void obraz_(int nr, int x, int y) {
    lv_obj_t *o = u_pole(tlo_, &st_pusty);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, POKAZ_OBRAZ[nr].header.w, POKAZ_OBRAZ[nr].header.h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(o, [](lv_event_t *e) {
      lv_draw_image_dsc_t d;
      lv_draw_image_dsc_init(&d);
      d.src = lv_event_get_user_data(e);
      lv_area_t a;
      lv_obj_get_coords(lv_event_get_target_obj(e), &a);
      lv_draw_image(lv_event_get_layer(e), &d, &a);
    }, LV_EVENT_DRAW_MAIN, (void *) &POKAZ_OBRAZ[nr]);
  }
#endif
  void podpis_() {
    const Krok &k = kroki_()[nr_];
    std::string t = TL(k.t);
    if (k.co == MOTYW) t += TL(pogoda::MOTYW_TXT[pogoda::motyw]);
    przyklad_ = pogoda::pokaz_przyklad;
    if (przyklad_) t += TL(" (przyklad)");
    u_txt(opis_, t);
  }
  void maluj_(int m) {
    pogoda::motyw_pokaz = m;
    motyw();
  }
  void koniec_() {
    ESP_LOGI("pokaz", "Koniec: ekran %d z %d", nr_ + 1, ILE);
    pogoda::pokaz = pogoda::pokaz_przyklad = false;
    if (pogoda::motyw_pokaz >= 0) maluj_(-1);
    wyk_widok.zwolnij();
    lv_obj_delete_async(tlo_);
    tlo_ = opis_ = pasek_ = belka_ = nullptr;
    if (gry_p) gry.start(G_BRAK);
    glowny();
  }

  lv_obj_t *tlo_ = nullptr, *belka_ = nullptr, *opis_ = nullptr, *pasek_ = nullptr;
  int nr_ = 0, motyw_ = 0;
  uint32_t od_ = 0;
  bool kolko_ = false, dotkniety_ = false, przyklad_ = false;
};
inline Pokaz pokaz;

}  // namespace kolaj
