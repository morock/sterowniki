#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include "esp_system.h"

namespace kolaj {

enum Gra : uint8_t { G_BRAK, G_BOMBA, G_POTWORKI, G_SAPER };
class Gry;
extern Gry gry;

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
  }

  void tick() {
    if (gra == G_BOMBA) {
      if (!wygrana && !przegrana && millis() - start_ms >= 90000) bomba_eksplozja();
    } else if (gra == G_POTWORKI) {
      if (!wygrana && !przegrana && millis() - start_ms >= 30000) {
        przegrana = true;
      } else if (!przegrana && millis() >= pot_nastepny) {
        pot_cel = los(9);
        pot_nastepny = millis() + 700;
      }
    }
    odswiez();
  }

  void klik(int i) {
    if (wygrana || przegrana) return;
    if (gra == G_BOMBA) klik_bomba(i);
    if (gra == G_POTWORKI) klik_potworki(i);
    if (gra == G_SAPER) klik_saper(i);
    odswiez();
  }

  void tryb_saper() {
    if (gra == G_SAPER) {
      saper_flaga = !saper_flaga;
      odswiez();
    }
  }

  void odswiez() {
    if (!status || kui.otwarty != E_GRY) return;
    if (gra == G_BOMBA) odswiez_bomba();
    if (gra == G_POTWORKI) odswiez_potworki();
    if (gra == G_SAPER) odswiez_saper();
  }

  void buduj(lv_obj_t *l) {
    status = nullptr;
    task = nullptr;
    for (auto &x : komorka) x = nullptr;
    if (gra == G_BRAK) {
      u_napis(l, "Wybierz gre", &lv_font_montserrat_16, 0xFFFFFF);
      u_przycisk_szer(l, "Bomba - rozbrajanie", LV_EVENT_CLICKED, A_GRA_BOMBA, 0xB23A3A);
      u_przycisk_szer(l, "Potworki - klikanie", LV_EVENT_CLICKED, A_GRA_POTWORKI, 0x1E88E5);
      u_przycisk_szer(l, "Saper - klasyczny", LV_EVENT_CLICKED, A_GRA_SAPER, 0x2E7D32);
      return;
    }
    status = u_napis(l, "", &lv_font_montserrat_16, 0xFFFFFF);
    u_przycisk_szer(l, "Wybierz gre", LV_EVENT_CLICKED, A_GRY, 0x1E88E5, &lv_font_montserrat_12);
    u_przycisk_szer(l, "Od nowa", LV_EVENT_CLICKED, A_GRA_START, 0x2E7D32, &lv_font_montserrat_12);
    if (gra == G_BOMBA) buduj_bomba(l);
    if (gra == G_POTWORKI) buduj_potworki(l);
    if (gra == G_SAPER) buduj_saper(l);
    odswiez();
  }

 private:
  static uint32_t los(uint32_t n) { return esp_random() % n; }

  uint32_t start_ms = 0, pot_nastepny = 0;
  int pot_cel = 0, pot_punkty = 0;
  int bomba_zadanie = 0, bomba_kabel = 0, bomba_pozycja = 0, bomba_symbol = 0;
  int bomba_seq[4] = {}, bomba_sym[3] = {};
  bool saper_flaga = false;
  uint8_t saper_miny[49] = {}, saper_otwarte[49] = {}, saper_flagi[49] = {};
  int saper_ile = 0;
  lv_obj_t *status = nullptr, *task = nullptr, *bomba_przycisk[4] = {}, *komorka[49] = {};

  void start_bomba() {
    bomba_zadanie = bomba_pozycja = bomba_symbol = 0;
    bomba_kabel = los(3);
    for (int i = 0; i < 4; i++) bomba_seq[i] = los(4);
    for (int i = 0; i < 3; i++) bomba_sym[i] = los(3);
  }

  void start_potworki() {
    pot_punkty = 0;
    pot_cel = los(9);
    pot_nastepny = millis() + 700;
  }

  void start_saper() {
    saper_flaga = false;
    saper_ile = 0;
    memset(saper_miny, 0, sizeof(saper_miny));
    memset(saper_otwarte, 0, sizeof(saper_otwarte));
    memset(saper_flagi, 0, sizeof(saper_flagi));
    int ile = 0;
    while (ile < 8) {
      int i = los(49);
      if (!saper_miny[i]) {
        saper_miny[i] = 1;
        ile++;
      }
    }
  }

  void klik_bomba(int i) {
    if (bomba_zadanie == 0) {
      if (i == bomba_kabel) bomba_zadanie = 1;
      else bomba_eksplozja();
      return;
    }
    if (bomba_zadanie == 1) {
      if (i == bomba_seq[bomba_pozycja]) {
        bomba_pozycja++;
        if (bomba_pozycja == 4) {
          bomba_zadanie = 2;
          bomba_pozycja = 0;
        }
      } else {
        bomba_eksplozja();
      }
      return;
    }
    if (bomba_zadanie == 2) {
      if (i == bomba_sym[bomba_pozycja]) {
        bomba_pozycja++;
        if (bomba_pozycja == 3) {
          bomba_zadanie = 3;
          wygrana = true;
        }
      } else {
        bomba_eksplozja();
      }
    }
  }

  void bomba_eksplozja() {
    przegrana = true;
    if (dzwieki.graj) dzwieki.graj(dzwieki.u.glosnosc, "a:d=8,o=5,b=180:c7,p,c7,p,c7");
  }

  void klik_potworki(int i) {
    if (i == pot_cel) {
      pot_punkty++;
      pot_cel = los(9);
      pot_nastepny = millis() + 700;
    }
  }

  void klik_saper(int i) {
    if (saper_flaga) {
      saper_flagi[i] = !saper_flagi[i];
      return;
    }
    if (saper_miny[i]) {
      przegrana = true;
      return;
    }
    saper_reveal(i);
    if (saper_ile == 49 - 8) wygrana = true;
  }

  int saper_sasiedzi(int i) {
    int x = i % 7, y = i / 7, n = 0;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++) {
        if (!dx && !dy) continue;
        int xx = x + dx, yy = y + dy;
        if (xx >= 0 && xx < 7 && yy >= 0 && yy < 7 && saper_miny[yy * 7 + xx]) n++;
      }
    return n;
  }

  void saper_reveal(int i) {
    if (i < 0 || i >= 49 || saper_miny[i] || saper_otwarte[i] || saper_flagi[i]) return;
    saper_otwarte[i] = 1;
    saper_ile++;
    if (saper_sasiedzi(i)) return;
    int x = i % 7, y = i / 7;
    for (int dy = -1; dy <= 1; dy++)
      for (int dx = -1; dx <= 1; dx++) {
        if (!dx && !dy) continue;
        int xx = x + dx, yy = y + dy;
        if (xx >= 0 && xx < 7 && yy >= 0 && yy < 7) saper_reveal(yy * 7 + xx);
      }
  }

  void buduj_bomba(lv_obj_t *l) {
    task = u_napis(l, "", &lv_font_montserrat_14, 0xFFD166);
    lv_obj_t *r = u_rzad(l, 44);
    for (int i = 0; i < 4; i++) {
      lv_obj_t *b = u_przycisk(r, "", gry_komorka_cb, LV_EVENT_CLICKED, i, i == 0 ? 0xB23A3A : i == 1 ? 0x1E88E5 :
                               i == 2 ? 0xC9A000 : 0x2E7D32, &lv_font_montserrat_12);
      lv_obj_set_size(b, 74, 40);
      bomba_przycisk[i] = b;
    }
  }

  void buduj_potworki(lv_obj_t *l) {
    for (int y = 0; y < 3; y++) {
      lv_obj_t *r = u_rzad(l, 62);
      for (int x = 0; x < 3; x++) {
        int i = y * 3 + x;
        lv_obj_t *b = u_przycisk(r, "", gry_komorka_cb, LV_EVENT_CLICKED, i, 0x2E7D32, &lv_font_montserrat_20);
        lv_obj_set_size(b, 62, 58);
        komorka[i] = b;
      }
    }
  }

  void buduj_saper(lv_obj_t *l) {
    lv_obj_t *mode = u_przycisk(l, "Tryb: odkryj", gry_tryb_cb, LV_EVENT_CLICKED, 0, 0x1E88E5, &lv_font_montserrat_12);
    lv_obj_set_width(mode, lv_pct(100));
    lv_obj_set_height(mode, 28);
    for (int y = 0; y < 7; y++) {
      lv_obj_t *r = u_rzad(l, 30);
      for (int x = 0; x < 7; x++) {
        int i = y * 7 + x;
        lv_obj_t *b = u_przycisk(r, "", gry_komorka_cb, LV_EVENT_CLICKED, i, 0x2C3846, &lv_font_montserrat_12);
        lv_obj_set_size(b, 30, 28);
        komorka[i] = b;
      }
    }
  }

  void odswiez_bomba() {
    int pozostalo = 90 - (millis() - start_ms) / 1000;
    if (wygrana) lv_label_set_text(status, "Rozbrojeno!");
    else if (przegrana) lv_label_set_text(status, "Bomba! Sprobuj od nowa");
    else lv_label_set_text(status, esphome::str_sprintf("Bomba: %d s", std::max(0, pozostalo)).c_str());
    if (!task) return;
    static const char *const K[3] = {"Czerwony", "Niebieski", "Zolty"};
    static const char *const N[4] = {"1", "2", "3", "4"};
    static const char *const S[3] = {"A", "B", "C"};
    if (bomba_zadanie == 0) {
      lv_label_set_text(task, esphome::str_sprintf("Zadanie 1: przecinaj %s", K[bomba_kabel]).c_str());
      for (int i = 0; i < 3; i++) {
        lv_label_set_text(lv_obj_get_child(bomba_przycisk[i], 0), K[i]);
        lv_obj_remove_flag(bomba_przycisk[i], LV_OBJ_FLAG_HIDDEN);
      }
      lv_obj_add_flag(bomba_przycisk[3], LV_OBJ_FLAG_HIDDEN);
    } else if (bomba_zadanie == 1) {
      lv_label_set_text(task, esphome::str_sprintf("Zadanie 2: naciskaj %d %d %d %d", bomba_seq[0] + 1,
                                                     bomba_seq[1] + 1, bomba_seq[2] + 1, bomba_seq[3] + 1).c_str());
      for (int i = 0; i < 4; i++) {
        lv_label_set_text(lv_obj_get_child(bomba_przycisk[i], 0), N[i]);
        lv_obj_remove_flag(bomba_przycisk[i], LV_OBJ_FLAG_HIDDEN);
      }
    } else if (bomba_zadanie == 2) {
      lv_label_set_text(task, esphome::str_sprintf("Zadanie 3: naciskaj %c %c %c",
                                                     'A' + bomba_sym[0], 'A' + bomba_sym[1], 'A' + bomba_sym[2]).c_str());
      for (int i = 0; i < 3; i++) {
        lv_label_set_text(lv_obj_get_child(bomba_przycisk[i], 0), S[i]);
        lv_obj_remove_flag(bomba_przycisk[i], LV_OBJ_FLAG_HIDDEN);
      }
      lv_obj_add_flag(bomba_przycisk[3], LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_label_set_text(task, "Wszystkie zadania wykonane!");
      for (int i = 0; i < 4; i++) lv_obj_add_flag(bomba_przycisk[i], LV_OBJ_FLAG_HIDDEN);
    }
  }

  void odswiez_potworki() {
    if (przegrana) lv_label_set_text(status, esphome::str_sprintf("Koniec: %d", pot_punkty).c_str());
    else lv_label_set_text(status, esphome::str_sprintf("Potworki: %d  czas: %d s", pot_punkty,
                                                        30 - (millis() - start_ms) / 1000).c_str());
    for (int i = 0; i < 9; i++)
      if (komorka[i]) lv_label_set_text(lv_obj_get_child(komorka[i], 0), i == pot_cel && !przegrana ? "M" : "");
  }

  void odswiez_saper() {
    if (wygrana) lv_label_set_text(status, "Saper: wygrana!");
    else if (przegrana) lv_label_set_text(status, "Saper: bomba!");
    else lv_label_set_text(status, esphome::str_sprintf("Saper: %d min", 8 - saper_flagi_ile()).c_str());
    for (int i = 0; i < 49; i++) {
      if (!komorka[i]) continue;
      const char *t = "";
      if (przegrana && saper_miny[i]) t = "*";
      else if (saper_flagi[i]) t = "F";
      else if (saper_otwarte[i]) {
        int n = saper_sasiedzi(i);
        static char buf[2] = {};
        if (n) {
          buf[0] = '0' + n;
          t = buf;
        }
      }
      lv_label_set_text(lv_obj_get_child(komorka[i], 0), t);
    }
  }

  int saper_flagi_ile() {
    int n = 0;
    for (uint8_t x : saper_flagi) n += x;
    return n;
  }

  static void gry_komorka_cb(lv_event_t *e) {
    gry.klik((int) (intptr_t) lv_event_get_user_data(e));
  }

  static void gry_tryb_cb(lv_event_t *e) {
    gry.tryb_saper();
    lv_label_set_text(lv_obj_get_child((lv_obj_t *) lv_event_get_target(e), 0), gry.saper_flaga ? "Tryb: flaga" : "Tryb: odkryj");
  }
};

inline Gry gry;

}  // namespace kolaj
