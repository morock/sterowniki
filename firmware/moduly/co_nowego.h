#pragma once
// =====================================================================
//  Co nowego (v0.67): Ustawienia -> Modul -> Co nowego. Historia zmian z changelog.txt (narzedzia/zmiany.py),
//  tylko po polsku. Po aktualizacji opis nowej wersji pokazuje się raz sam, gdy ktoś jest przy ekranie.
//  Cała historia (ok. 26 kB) tam, gdzie jest miejsce; na zwykłych 4 MB 10 ostatnich wersji.
// =====================================================================
#if __has_include("sdkconfig.h")
#include "sdkconfig.h"
#endif
#if !defined(ZMIANY_WSZYSTKIE) && (defined(Z_AWARYJNYM) || defined(CONFIG_ESPTOOLPY_FLASHSIZE_16MB))
#define ZMIANY_WSZYSTKIE
#endif
#include <cstring>
#include <string>
#include "zmiany_dane.h"

namespace kolaj {

constexpr int ZM_ILE = sizeof(ZM_WERSJE) / sizeof(ZM_WERSJE[0]);
inline void zm_kod(std::string &t, uint8_t k) {
  if (k < 128) t += (char) k;
  else zm_kod(t, ZM_PARY[k - 128][0]), zm_kod(t, ZM_PARY[k - 128][1]);
}
inline std::string zm_tekst(int nr) {
  std::string t;
  if (nr < 0 || nr >= ZM_ILE) return t;
  t.reserve((ZM_OD[nr + 1] - ZM_OD[nr]) * 2);
  for (int i = ZM_OD[nr]; i < ZM_OD[nr + 1]; i++) zm_kod(t, ZM_DANE[i]);
  return t;
}
// "0.67-43.01" (dopisek płytki) to wersja 0.67; nieznana: -1
inline int zm_szukaj(const char *wersja) {
  const size_t n = strcspn(wersja, "-");
  for (int i = 0; i < ZM_ILE; i++)
    if (strlen(ZM_WERSJE[i][0]) == n && strncmp(ZM_WERSJE[i][0], wersja, n) == 0) return i;
  return -1;
}

#ifndef ZMIANY_SAMA_LOGIKA
inline lv_obj_t *u_kafel_opis(lv_obj_t *r, int w, int h, const std::string &n, const std::string &o, int akcja, bool wybrany);  // ekrany.h
// opis zmian w wierszach; sam numer wersji ("v0.94") to nagłówek
inline void zm_wiersze(lv_obj_t *l, const std::string &t) {
  for (size_t a = 0; a < t.size();) {
    const size_t b = std::min(t.find('\n', a), t.size());
    const std::string x = t.substr(a, b - a);
    a = b + 1;
    if (x.size() < 12 && x[0] == 'v' && x[1] >= '0' && x[1] <= '9') {
      u_napis(l, x.c_str(), &lv_font_montserrat_14, 0x81C995);
      continue;
    }
    lv_obj_t *r = u_pole(l, &st_wiersz);
    lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(r, 6, 0);
    lv_obj_t *n = u_napis(r, x.c_str(), &lv_font_montserrat_12, 0xE0E6EC);
    lv_obj_set_width(n, lv_pct(100));
    lv_label_set_long_mode(n, LV_LABEL_LONG_WRAP);
  }
}
class CoNowego {
 public:
  static const int NA_STRONIE = 12;
  int otwarta = -1, strona = 0;
  // co: ostatnio widziana wersja w NVS; bez wpisu = nowy moduł albo pierwszy raz po 0.66
  void start(const char *wersja) {
    ta_ = zm_szukaj(wersja);
    snprintf(moja_, sizeof(moja_), "%.*s", (int) strcspn(wersja, "-"), wersja);
    char byla[12] = "";
    size_t n = sizeof(byla);
    nvs_handle_t h;
    if (nvs_open("nowosci", NVS_READONLY, &h) == ESP_OK) {
      size_t p = 0;
      const bool stary = nvs_get_blob(h, "proby", nullptr, &p) == ESP_OK;  // już się kiedyś aktualizował
      if (nvs_get_str(h, "widziana", byla, &n) != ESP_OK) strcpy(byla, stary ? "?" : "");
      nvs_close(h);
    }
#ifdef ZMIANY_WSZYSTKIE
    const int b = zm_szukaj(byla);
    if (ta_ >= 0 && b > ta_) wiele_ = std::min(b - ta_, 10);
#endif
    czeka_ = byla[0] && strcmp(byla, moja_) != 0 && ta_ >= 0;
    if (!czeka_ && strcmp(byla, moja_) != 0) zapisz_();
  }
  bool czeka() const { return czeka_; }
  void pokaz_nowa() {
    czeka_ = false;
    zapisz_();
    otwarta = ta_;
  }
  void lista() { otwarta = -1, strona = 0, wiele_ = 1; }
  void kartka(int o) { strona = std::max(0, std::min((ZM_ILE - 1) / NA_STRONIE, strona + o)); }
  std::string tytul() const { return otwarta < 0 ? TL("Co nowego") : std::string("v") + ZM_WERSJE[otwarta][0] + "   " + ZM_WERSJE[otwarta][1]; }
  void buduj(lv_obj_t *l) {
    if (otwarta >= 0) {
#ifdef ZMIANY_WSZYSTKIE
      if (wiele_ > 1 && otwarta == ta_)  // zaraz po aktualizacji: wszystko od poprzedniej wersji
        for (int i = ta_; i < ta_ + wiele_; i++) zm_wiersze(l, std::string("v") + ZM_WERSJE[i][0] + "\n" + zm_tekst(i));
      else
#endif
        zm_wiersze(l, zm_tekst(otwarta));
      return;
    }
    lv_obj_t *r = nullptr;
    const int od = strona * NA_STRONIE;
    for (int i = 0; i < NA_STRONIE && od + i < ZM_ILE; i++) {
      if (i % 3 == 0) r = u_rzad(l, 36);
      u_kafel_opis(r, 98, 36, (std::string("v") + ZM_WERSJE[od + i][0]).c_str(), ZM_WERSJE[od + i][1], A_ZM0 + i, od + i == ta_);
    }
    if (ZM_ILE > NA_STRONIE) {
      r = u_rzad(l, 32);
      lv_obj_set_size(u_przycisk(r, "Nowsze", akcja_cb, LV_EVENT_CLICKED, A_ZM_NOWSZE), 98, 32);
      lv_obj_t *n = u_napis(r, esphome::str_sprintf("%d / %d", strona + 1, (ZM_ILE - 1) / NA_STRONIE + 1).c_str(), &lv_font_montserrat_12, 0xC8D0D8);
      lv_obj_set_width(n, 98);
      lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
      lv_obj_set_size(u_przycisk(r, "Starsze", akcja_cb, LV_EVENT_CLICKED, A_ZM_STARSZE), 98, 32);
    }
#ifdef ZMIANY_WSZYSTKIE
    u_opis(l, "Stuknij wersje, zeby zobaczyc, co sie zmienilo.");
#else
    u_opis(l, "Stuknij wersje, zeby zobaczyc, co sie zmienilo. Starsze: morock.github.io/sterowniki");
#endif
  }

 private:
  void zapisz_() {
    nvs_handle_t h;
    if (nvs_open("nowosci", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_str(h, "widziana", moja_) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }
  char moja_[12] = "";
  int ta_ = -1, wiele_ = 1;  // wiele_: ile wersji doszło przy ostatniej aktualizacji
  bool czeka_ = false;
};
inline CoNowego co_nowego;
#endif

}  // namespace kolaj
