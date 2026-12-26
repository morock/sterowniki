// =====================================================================
//  Pilot do radia (v0.54, włącza go pilot.yaml). Od v0.62: Menu -> Wybierz modul -> Radio, na ekranie głównym
//
//  Ten moduł sam nie gra. Przez Home Assistanta steruje odtwarzaczem "Radio" na większym module
//  (4,3", 3,5" albo 7"), więc tam niczego nie trzeba zmieniać. Stan i głośność też przychodzą z HA.
//  Zatrzymanie to pauza: po "stop" radio43.h uznałoby, że strumień się zerwał, i po 20 s zagrałoby znowu.
// =====================================================================
#pragma once
#ifdef PILOT_RADIA
#include <string>
#include <vector>
#include "jezyk.h"
#include "nvs.h"
#include "pamiec.h"
#include "pogoda.h"
#include "kociol_ui.h"
#include "radio_stacje.h"

namespace kolaj {

class Pilot {
 public:
  static const int NA_STRONIE = 6;
  enum Klawisz { K_POPRZ, K_GRAJ, K_NAST, K_CISZEJ, K_GLOSNIEJ, K_STRONA_M, K_KATEGORIA, K_STRONA_P, K_STACJA0, KLAWISZY = K_STACJA0 + NA_STRONIE };
  struct Gracz {
    std::string encja, nazwa;
    bool jest = false, gra = false;
    float glos = -1;  // 0..1, -1 = nieznana
  };
  std::vector<Gracz> g;
  int stacja = 0;       // ostatnio wybrana tutaj; stacji włączonej na samym radiu pilot nie zna
  bool moja = false;    // teraz gra stacja wybrana tutaj
  // co: 0 = graj adres, 1 = pauza, 2 = głośność; ustawia pilot.yaml
  void (*wyslij)(int co, const std::string &encja, const char *url, float glos) = nullptr;

  void start() {
    nvs_handle_t h;
    int16_t s = 0;
    if (pogoda::pamiec.otworz("kolaj_pilot", NVS_READONLY, &h) == ESP_OK) {
      nvs_get_i16(h, "stacja", &s);
      nvs_close(h);
    }
    if (s >= 0 && s < radio::LICZBA) stacja = s;
    strona_do_(stacja);
  }
  // odpowiedzi z Home Assistanta; nieistniejący odtwarzacz nie odpowiada wcale
  void stan(int i, const std::string &s) {
    Gracz &x = g[i];
    x.jest = s != "unavailable" && s != "unknown" && !s.empty();
    x.gra = s == "playing" || s == "buffering";
    if (!x.gra && i == ktory_() && esphome::millis() - klik_ > 5000) moja = false;
    // to samo radio może mieć w Home Assistancie dwie nazwy - bierze tę, która odpowiada
    if (x.jest && (ktory_() < 0 || !g[ktory_()].jest || g[ktory_()].nazwa != nazwa_) && (x.nazwa == nazwa_ || nazwa_.empty())) wybrany_ = i;
    odswiez();
  }
  void glosnosc(int i, const std::string &s) {
    g[i].glos = s.empty() || s == "None" ? -1 : strtof(s.c_str(), nullptr);
    odswiez();
  }
  // radio wybrane jako odczyt ekranu głównego (uklad.u.zrodlo = "@" + nazwa)
  void wybierz(const std::string &nazwa) {
    if (nazwa != nazwa_) moja = false;
    nazwa_ = nazwa;
    wybrany_ = -1;
    for (int i = 0; i < (int) g.size(); i++)
      if (g[i].nazwa == nazwa && (wybrany_ < 0 || g[i].jest)) wybrany_ = i;
    odswiez();
  }
  uint32_t podpis() const {  // zmienia się, gdy radio pojawi się, zniknie, zacznie albo przestanie grać
    uint32_t x = 1;
    for (const auto &r : g) x = x * 4 + r.jest * 2 + r.gra;
    return x;
  }
  void klik(int k) {
    const int i = ktory_();
    if (k == K_STRONA_M || k == K_STRONA_P) {
      strona_ = (strona_ + (k == K_STRONA_P ? 1 : stron_() - 1)) % stron_();
    } else if (k == K_KATEGORIA) {
      const int kat = radio::STACJE[radio::KOLEJNOSC[strona_ * NA_STRONIE]].kat;
      int n = strona_ * NA_STRONIE;
      while (n < radio::LICZBA && radio::STACJE[radio::KOLEJNOSC[n]].kat == kat) n++;
      strona_ = n < radio::LICZBA ? n / NA_STRONIE + (n % NA_STRONIE ? 1 : 0) : 0;
      if (strona_ >= stron_()) strona_ = 0;
    } else if (i >= 0 && g[i].jest && wyslij) {
      Gracz &x = g[i];
      if (k == K_CISZEJ || k == K_GLOSNIEJ) {
        const float v = roundf((x.glos < 0 ? 0.05f : x.glos) * 20) / 20 + (k == K_GLOSNIEJ ? 0.05f : -0.05f);
        x.glos = std::min(1.0f, std::max(0.05f, v));
        wyslij(2, x.encja, "", x.glos);
      } else if (k == K_GRAJ && x.gra) {
        wyslij(1, x.encja, "", 0);
        x.gra = moja = false;
      } else if (k == K_GRAJ) {
        graj_(stacja);
      } else if (k == K_POPRZ || k == K_NAST) {
        int n = 0;
        while (n < radio::LICZBA - 1 && radio::KOLEJNOSC[n] != stacja) n++;
        graj_(radio::KOLEJNOSC[(n + (k == K_NAST ? 1 : radio::LICZBA - 1)) % radio::LICZBA]);
        strona_do_(stacja);
      } else if (k >= K_STACJA0 && strona_ * NA_STRONIE + k - K_STACJA0 < radio::LICZBA) {
        graj_(radio::KOLEJNOSC[strona_ * NA_STRONIE + k - K_STACJA0]);
      }
    }
    odswiez();
  }

  // ekran główny V_RADIO; nagłówek rysuje ekrany.h, w rogu zostaje miejsce na zębatkę
  void buduj(lv_obj_t *s) {
    lv_obj_t *k = u_pole(s, &st_karta);
    lv_obj_set_pos(k, 4, 31);
    lv_obj_set_size(k, 312, 43);
    lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
    tyt_ = u_napis_xy(k, 0, -3, "", &lv_font_montserrat_16, 0xFFFFFF);
    opis_ = u_napis_xy(k, 0, 18, "", &lv_font_montserrat_12, 0xC8D0D8);
    for (lv_obj_t *o : {tyt_, opis_}) {
      lv_obj_set_width(o, 300);
      lv_label_set_long_mode(o, LV_LABEL_LONG_CLIP);
    }
    auto klawisz = [s](const char *t, int nr, int x, int y, int w, int h, uint32_t kol, const lv_font_t *f) {
      lv_obj_t *b = u_przycisk(s, t, akcja_cb, LV_EVENT_CLICKED, A_PILOT0 + nr, kol, f);
      lv_obj_set_pos(b, x, y);
      lv_obj_set_size(b, w, h);
      return b;
    };
    static const char *const S[5] = {LV_SYMBOL_PREV, LV_SYMBOL_PLAY, LV_SYMBOL_NEXT, LV_SYMBOL_MINUS, LV_SYMBOL_PLUS};
    for (int i = 0; i < 5; i++) {
      lv_obj_t *b = klawisz(S[i], i, 4 + i * 63, 78, 60, 34, i == K_GRAJ ? 0x2E7D32 : 0, &lv_font_montserrat_16);
      if (i == K_GRAJ) graj_l_ = lv_obj_get_child(b, 0);
    }
    klawisz(LV_SYMBOL_LEFT, K_STRONA_M, 4, 116, 50, 28, 0, &lv_font_montserrat_14);
    kat_l_ = lv_obj_get_child(klawisz("", K_KATEGORIA, 58, 116, 204, 28, 0x1E88E5, &lv_font_montserrat_14), 0);
    klawisz(LV_SYMBOL_RIGHT, K_STRONA_P, 266, 116, 50, 28, 0, &lv_font_montserrat_14);
    for (int i = 0; i < NA_STRONIE; i++) {
      const int w = i < 2 ? 154 : 125;  // dwa dolne rzędy omijają zębatkę
      st_[i] = klawisz("", K_STACJA0 + i, 4 + i % 2 * (w + 4), 148 + i / 2 * 31, w, 27, 0, &lv_font_montserrat_12);
      lv_obj_t *n = lv_obj_get_child(st_[i], 0);
      lv_obj_set_size(n, lv_pct(100), 15);  // jeden wiersz, reszta nazwy jako kropki
      lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
      lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
    }
  }
  void odswiez() {
    if (kui.jest != V_RADIO) return;
    const int i = ktory_();
    const bool jest = i >= 0 && g[i].jest;
    u_txt(tyt_, pogoda::bez_ogonkow(radio::STACJE[stacja].nazwa));
    std::string t = TL("Brak radia w Home Assistancie - wlacz je");
    if (jest) {
      t = g[i].gra ? moja ? TL("gra") : TL("gra (stacja wybrana gdzie indziej)") : TL("zatrzymane");
      if (g[i].glos >= 0) t += esphome::str_sprintf(", %.0f %%", g[i].glos * 100);
    }
    u_txt(opis_, t);
    lv_label_set_text(graj_l_, jest && g[i].gra ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    const int od = strona_ * NA_STRONIE;
    u_txt(kat_l_, pogoda::bez_ogonkow(radio::KATEGORIE[radio::STACJE[radio::KOLEJNOSC[od]].kat]) + esphome::str_sprintf("  %d/%d", strona_ + 1, stron_()));
    for (int n = 0; n < NA_STRONIE; n++) {
      const bool ma = od + n < radio::LICZBA;
      lv_obj_set_style_opa(st_[n], ma ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
      if (!ma) continue;
      const int s = radio::KOLEJNOSC[od + n];
      u_txt(lv_obj_get_child(st_[n], 0), pogoda::bez_ogonkow(radio::STACJE[s].nazwa));
      u_przycisk_kolor(st_[n], s == stacja ? 0x2E7D32 : 0x2C3846);
    }
  }

 private:
  int ktory_() const { return wybrany_ < (int) g.size() ? wybrany_ : -1; }
  static int stron_() { return (radio::LICZBA + NA_STRONIE - 1) / NA_STRONIE; }
  void strona_do_(int s) {
    for (int n = 0; n < radio::LICZBA; n++)
      if (radio::KOLEJNOSC[n] == s) strona_ = n / NA_STRONIE;
  }
  void graj_(int s) {
    Gracz &x = g[ktory_()];
    wyslij(0, x.encja, radio::STACJE[s].url, 0);
    klik_ = esphome::millis();
    moja = x.gra = true;  // zaraz potwierdzi to Home Assistant
    if (s == stacja) return;
    stacja = s;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_pilot", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_i16(h, "stacja", s) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }
  std::string nazwa_;
  int wybrany_ = 0, strona_ = 0;
  uint32_t klik_ = 0;
  lv_obj_t *tyt_ = nullptr, *opis_ = nullptr, *graj_l_ = nullptr, *kat_l_ = nullptr, *st_[NA_STRONIE] = {};
};
inline Pilot pilot;

}  // namespace kolaj
#endif
