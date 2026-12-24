// =====================================================================
//  EspTool - dziennik zdarzeń na stronach we flashu (v0.43)
//
//  W RAM jest tylko bieżąca strona (8 wpisów, ok. 0,8 kB). Pełna strona idzie do pamięci flash (NVS) i jest
//  czytana dopiero, gdy ktoś otworzy dziennik. Bieżąca zapisuje się też co godzinę, przed restartem i przy
//  alarmie, więc dziennik zostaje po restarcie także bez karty SD.
//  Bez ekranu i karty SD - test na komputerze: narzedzia/test_dziennik.cpp
// =====================================================================
#pragma once
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include "nvs.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "pamiec.h"

namespace pogoda {

struct Wpis {
  time_t czas;  // 0 = jeszcze nieznany (przed synchronizacją zegara), NIEZNANY = już się nie dowiemy
  uint32_t ms;  // millis() w chwili zdarzenia
  uint8_t kat;
  bool na_sd;
  char tekst[80];
};

class Strony {
 public:
  static const int WPISOW = 8;  // na stronie
  static const int STRON = 16;  // v0.52: 128 wpisów; wcześniej 4 strony, a z PSRAM 8
  static const time_t NIEZNANY = 1;
  struct Strona {
    uint32_t znak, nr, ile, rez;
    Wpis w[WPISOW];
  };

  // bieżąca strona, nullptr = zabrakło RAM
  Strona *biezaca() {
    if (b_) return b_;
    b_ = (Strona *) calloc(1, sizeof(Strona));
    if (!b_) return nullptr;
    // najnowsza strona z poprzedniego uruchomienia jest dopisywana dalej
    if (auto *x = (Strona *) malloc(sizeof(Strona))) {
      for (int i = 0; i < 8; i++) {  // strony sprzed v0.52 leżą pod innymi numerami
        if (!czytaj_(i, *x, false) || (int) (x->nr % STRON) == i || (x->nr % 4 != (uint32_t) i && x->nr % 8 != (uint32_t) i)) continue;
        if (pisz_(*x)) usun_(i);
      }
      for (int i = 0; i < STRON; i++) {
        if (!czytaj_(i, *x)) continue;
        zastane_ = true;
        if (do_sd_(*x)) bez_sd_ |= 1 << i;
        if (!b_->znak || x->nr > b_->nr) *b_ = *x;
      }
      free(x);
    }
    for (uint32_t i = 0; i < b_->ile; i++)
      if (!b_->w[i].czas) b_->w[i].czas = NIEZNANY;  // millis() z poprzedniego uruchomienia nic już nie znaczy
    if (!b_->znak) b_->znak = ZNAK, b_->nr = STRON;
    return b_;
  }
  bool zastane() const { return zastane_; }  // we flashu był dziennik z poprzednich uruchomień

  // miejsce na nowy wpis (wyzerowane); po wypełnieniu wołać zapisana_zmiana()
  Wpis *nowy() {
    if (!biezaca()) return nullptr;
    if (b_->ile >= WPISOW) {
      if (brudna_) zapisz();
      const int i = b_->nr % STRON, n = (b_->nr + 1) % STRON;
      ustaw_(bez_sd_, i, !brudna_ && do_sd_(*b_));
      ustaw_(bez_czasu_, i, !brudna_ && bez_czasu(*b_));
      ustaw_(bez_sd_, n, false);  // najstarsza strona zaraz zniknie
      ustaw_(bez_czasu_, n, false);
      const uint32_t nr = b_->nr + 1;
      memset(b_, 0, sizeof(*b_));
      b_->znak = ZNAK, b_->nr = nr;
    }
    Wpis *w = &b_->w[b_->ile++];
    memset(w, 0, sizeof(*w));
    brudna_ = true;
    return w;
  }
  void zmieniona() { brudna_ = true; }
  bool pelna() const { return b_ && b_->ile >= WPISOW; }

  bool zapisz() {
    if (!b_ || !brudna_ || !b_->ile) return true;
    ost_zapis_ = esphome::millis();
    if (!pisz_(*b_)) return false;
    brudna_ = false;
    return true;
  }
  // alarm od razu, ale nie częściej niż co minutę; reszta najpóźniej po godzinie
  void zapisz_po(uint32_t ile_ms) {
    if (brudna_ && esphome::millis() - ost_zapis_ >= ile_ms) zapisz();
  }

  int ile() {
    if (!biezaca()) return 0;
    int n = b_->ile;
    for (int i = 1; i < STRON; i++) n += jest_(b_->nr - i) ? WPISOW : 0;
    return n;
  }

  // Od najnowszego wpisu: f(wpis, z_tego_uruchomienia) zwraca false = dość.
  template<typename F> void od_najnowszych(F f) {
    if (!biezaca()) return;
    for (int i = b_->ile - 1; i >= 0; i--)
      if (!f(b_->w[i], true)) return;
    auto *x = (Strona *) malloc(sizeof(Strona));
    if (!x) return;
    for (int i = 1, dalej = 1; i < STRON && dalej; i++) {
      const uint32_t nr = b_->nr - i;
      if (!czytaj_(nr % STRON, *x) || x->nr != nr) break;
      const bool teraz = bez_czasu_ >> (nr % STRON) & 1;
      for (int k = x->ile - 1; k >= 0 && dalej; k--) dalej = f(x->w[k], teraz);
    }
    free(x);
  }

  // Zegar już znany: uzupełnia czas wpisów z tego uruchomienia, także na zapisanych stronach.
  void ustal_czas(time_t start) {
    if (!biezaca()) return;
    if (bez_czasu(*b_)) popraw_czas_(*b_, start), brudna_ = true;
    zapisane_(bez_czasu_, [&](Strona &s) { return popraw_czas_(s, start), true; });
  }
  // Wpisy, których nie ma jeszcze na karcie: f(strona) zapisuje je i zaznacza; false = nie udało się.
  template<typename F> void na_karte(F f) {
    if (!biezaca()) return;
    if (!zapisane_(bez_sd_, f) || !do_sd_(*b_)) return;
    if (f(*b_)) brudna_ = true;
  }
  static bool na_sd_gotowy(const Wpis &w) { return !w.na_sd && w.czas > NIEZNANY; }
  static bool bez_czasu(const Strona &s) {
    for (uint32_t i = 0; i < s.ile; i++)
      if (!s.w[i].czas) return true;
    return false;
  }

 private:
  static const uint32_t ZNAK = 0x445A4E31;  // "DZN1"
  static void ustaw_(uint16_t &maska, int i, bool tak) { maska = (maska & ~(1 << i)) | tak << i; }
  static bool do_sd_(const Strona &s) {
    for (uint32_t i = 0; i < s.ile; i++)
      if (!s.w[i].na_sd && s.w[i].czas != NIEZNANY) return true;
    return false;
  }
  static void popraw_czas_(Strona &s, time_t start) {
    for (uint32_t i = 0; i < s.ile; i++)
      if (!s.w[i].czas) s.w[i].czas = start + s.w[i].ms / 1000;
  }
  // strony z maski: odczyt, f, zapis; false = przerwane
  template<typename F> bool zapisane_(uint16_t &maska, F f) {
    ustaw_(maska, b_->nr % STRON, false);  // bieżącą zajmuje się wołający
    if (!maska) return true;
    auto *x = (Strona *) malloc(sizeof(Strona));
    if (!x) return false;
    bool ok = true;
    for (int i = STRON - 1; i > 0 && ok; i--) {  // od najstarszej
      const uint32_t nr = b_->nr - i;
      const int k = nr % STRON;
      if (!(maska >> k & 1)) continue;
      if (czytaj_(k, *x) && x->nr == nr) ok = f(*x) && pisz_(*x);
      if (ok) ustaw_(maska, k, false);
    }
    free(x);
    return ok;
  }
  struct Klucz { char k[4]; };
  static Klucz klucz_(int i) { return {{'s', char('0' + i), 0, 0}}; }
  static void usun_(int i) {
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_dz", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_erase_key(h, klucz_(i).k);
    nvs_commit(h);
    nvs_close(h);
  }
  static bool czytaj_(int i, Strona &s, bool na_miejscu = true) {
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_dz", NVS_READONLY, &h) != ESP_OK) return false;
    size_t ile = 0;
    bool ok = nvs_get_blob(h, klucz_(i).k, nullptr, &ile) == ESP_OK && ile == sizeof(s) && nvs_get_blob(h, klucz_(i).k, &s, &ile) == ESP_OK;
    nvs_close(h);
    if (!ok || s.znak != ZNAK || s.ile > WPISOW || (na_miejscu && (int) (s.nr % STRON) != i)) return false;
    for (auto &w : s.w) w.tekst[sizeof(w.tekst) - 1] = 0;
    return true;
  }
  bool jest_(uint32_t nr) const {
    if (b_->nr - nr >= STRON) return false;
    nvs_handle_t h;
    if (pamiec.otworz("pogoda_dz", NVS_READONLY, &h) != ESP_OK) return false;
    size_t ile = 0;
    const bool ok = nvs_get_blob(h, klucz_(nr % STRON).k, nullptr, &ile) == ESP_OK && ile == sizeof(Strona);
    nvs_close(h);
    return ok;
  }
  static bool pisz_(const Strona &s) {
    if (pamiec.ciasno()) return false;  // wtedy dziennik jest tylko w RAM (i na karcie SD)
    nvs_handle_t h;
    esp_err_t e = pamiec.otworz("pogoda_dz", NVS_READWRITE, &h);
    if (e == ESP_OK) {
      e = nvs_set_blob(h, klucz_(s.nr % STRON).k, &s, sizeof(s));
      if (e == ESP_OK) e = nvs_commit(h);
      nvs_close(h);
    }
    if (e != ESP_OK) ESP_LOGW("dziennik", "Dziennik nie zapisany we flashu: %s", esp_err_to_name(e));
    return e == ESP_OK;
  }
  Strona *b_ = nullptr;
  bool brudna_ = false, zastane_ = false;
  uint16_t bez_sd_ = 0, bez_czasu_ = 0;  // zapisane strony do uzupełnienia
  uint32_t ost_zapis_ = 0;
};

}  // namespace pogoda
