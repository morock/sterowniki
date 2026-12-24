// =====================================================================
//  Pilot do radia: Menu -> Radio (v0.54, włącza go pilot.yaml)
//
//  Ten moduł sam nie gra. Przez Home Assistanta steruje odtwarzaczem "Radio" na większym module
//  (4,3" albo 3,5"), więc tam niczego nie trzeba zmieniać. Stan i głośność też przychodzą z HA.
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
  enum Klawisz { K_POPRZ, K_GRAJ, K_NAST, K_CISZEJ, K_GLOSNIEJ, K_STRONA_M, K_KATEGORIA, K_STRONA_P, K_RADIO, K_STACJA0, KLAWISZY = K_STACJA0 + NA_STRONIE };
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
    if (ktory_() < 0 || !g[ktory_()].jest) wybrany_ = x.jest ? i : wybrany_;
    odswiez();
  }
  void glosnosc(int i, const std::string &s) {
    g[i].glos = s.empty() || s == "None" ? -1 : strtof(s.c_str(), nullptr);
    odswiez();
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
    } else if (k == K_RADIO) {
      for (int n = 1; n <= (int) g.size(); n++)
        if (g[(i + n) % g.size()].jest) {
          wybrany_ = (i + n) % g.size();
          moja = false;
          break;
        }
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

  void buduj(lv_obj_t *l) {
    lv_obj_t *k = u_karta(l, "", 0xFFFFFF);
    kui.a[0] = lv_obj_get_child(k, 0);
    kui.a[1] = u_opis(k, "");
    static const char *const S[5] = {LV_SYMBOL_PREV, LV_SYMBOL_PLAY, LV_SYMBOL_NEXT, LV_SYMBOL_MINUS, LV_SYMBOL_PLUS};
    lv_obj_t *r = u_rzad(l, 34);
    for (int i = 0; i < 5; i++) {
      lv_obj_t *b = u_przycisk(r, S[i], akcja_cb, LV_EVENT_CLICKED, A_PILOT0 + i, i == K_GRAJ ? 0x2E7D32 : 0, &lv_font_montserrat_16);
      lv_obj_set_height(b, 34);
      lv_obj_set_flex_grow(b, 1);
      if (i == K_GRAJ) graj_l_ = lv_obj_get_child(b, 0);
    }
    r = u_rzad(l, 28);
    static const char *const T[3] = {LV_SYMBOL_LEFT, "", LV_SYMBOL_RIGHT};
    for (int i = 0; i < 3; i++) {
      lv_obj_t *b = u_przycisk(r, T[i], akcja_cb, LV_EVENT_CLICKED, A_PILOT0 + K_STRONA_M + i, i == 1 ? 0x1E88E5 : 0);
      lv_obj_set_size(b, 50, 28);
      if (i == 1) lv_obj_set_flex_grow(b, 1);
      if (i == 1) kat_l_ = lv_obj_get_child(b, 0);
    }
    for (int i = 0; i < NA_STRONIE; i++) {
      if (i % 2 == 0) r = u_rzad(l, 28);
      st_[i] = u_przycisk(r, "", akcja_cb, LV_EVENT_CLICKED, A_PILOT0 + K_STACJA0 + i, 0, &lv_font_montserrat_12);
      lv_obj_set_height(st_[i], 28);
      lv_obj_set_flex_grow(st_[i], 1);
      lv_obj_t *n = lv_obj_get_child(st_[i], 0);
      lv_obj_set_width(n, lv_pct(100));
      lv_label_set_long_mode(n, LV_LABEL_LONG_DOT);
      lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
    }
    if (g.size() > 1) u_przycisk_szer(l, "Inne radio", LV_EVENT_CLICKED, A_PILOT0 + K_RADIO, 0);
    odswiez();
  }
  void odswiez() {
    if (kui.otwarty != E_PILOT || !kui.a[0]) return;
    const int i = ktory_();
    const bool jest = i >= 0 && g[i].jest;
    u_txt(kui.a[0], pogoda::bez_ogonkow(radio::STACJE[stacja].nazwa));
    std::string t = TL("Nie widze radia w Home Assistancie. Sprawdz, czy modul z radiem jest wlaczony.");
    if (jest) {
      t = g[i].nazwa + ": " + (g[i].gra ? moja ? TL("gra") : TL("gra (stacja wybrana gdzie indziej)") : TL("zatrzymane"));
      if (g[i].glos >= 0) t += esphome::str_sprintf(", %.0f %%", g[i].glos * 100);
    }
    u_txt(kui.a[1], t);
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
  int wybrany_ = 0, strona_ = 0;
  uint32_t klik_ = 0;
  lv_obj_t *graj_l_ = nullptr, *kat_l_ = nullptr, *st_[NA_STRONIE] = {};
};
inline Pilot pilot;

}  // namespace kolaj
#endif
