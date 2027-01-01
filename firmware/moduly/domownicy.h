// =====================================================================
//  Panele domowników za PIN-em i menu serwisowe
//
//  Menu -> Domownicy -> osoba -> 4 cyfry -> własny panel: 9 przycisków (3x3), które przełączają
//  urządzenia i automatyzacje w Home Assistancie. Przycisk bez encji tylko wysyła zdarzenie esphome.domownik.
//  Nazwę zmienia się przytrzymaniem przycisku.
//  Osoba z uprawnieniem "serwis"
//  ma dodatkowo menu serwisowe: rzadko używane ustawienia, imiona i kasowanie PIN-ów.
//
//  PIN ustawia sobie sama osoba przy pierwszym wejściu (dwa razy ten sam). W pamięci jest tylko jego skrót,
//  nie da się go odczytać ani z panelu WWW, ani z Home Assistanta; serwis może go tylko skasować.
//  Imiona i przyciski są wyłącznie w pamięci modułów, nigdy w programie.
//  Osoba dodana na jednym module pojawia się na wszystkich, z tym samym PIN-em i przyciskami (osoby.h).
//  PIN zatrzymuje dzieci i gości przy ekranie. Panel WWW i Home Assistant mają własne zabezpieczenia.
// =====================================================================
#pragma once
#include <cstring>
#include <memory>
#include <string>
#include "jezyk.h"
#include "nvs.h"
#include "esp_random.h"
#include "mbedtls/md.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "pamiec.h"
#include "pogoda.h"
#include "kociol_ui.h"
#include "wyniki.h"
#include "osoby.h"

namespace kolaj {

struct DomUst {
  uint32_t magic;
  uint8_t blokada;  // ustawienia techniczne tylko po PIN-ie serwisu
  uint8_t dzieci;   // tryb dla dzieci (v0.39)
  uint8_t osobno;   // v0.41: 1 = osoby tylko na tym module, bez wymiany z innymi (osoby.h)
  uint8_t rez;
  Domownik o[OSOB];
};
static const uint32_t DOM_MAGIC = 0x444F4D31;  // "DOM1"

// jaka akcja Home Assistanta pasuje do encji
inline const char *dom_akcja(const std::string &encja) {
  const std::string d = encja.substr(0, encja.find('.'));
  if (d == "scene" || d == "script") return d == "scene" ? "scene.turn_on" : "script.turn_on";
  if (d == "button") return "button.press";
  if (d == "input_button") return "input_button.press";
  return "homeassistant.toggle";  // także automation: włącza i wyłącza automatyzację
}
inline bool dom_encja_ok(const std::string &e) {
  if (e.size() >= sizeof(DomPrzycisk::encja)) return false;
  for (char c : e)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.' || c == ':')) return false;
  const size_t k = e.find_first_of(".:");
  return k != std::string::npos && k > 0 && k + 1 < e.size();
}

class Domownicy {
 public:
  DomUst u{};
  int osoba = -1;    // zalogowana
  int cel = 0;       // ekran do otwarcia po PIN-ie (serwis, gry), 0 = panel osoby
  int po_pinie = 0;  // cel dla osoby wybranej z listy
  enum Etap { PIN, NOWY, POWTORZ } etap = PIN;

  void wczytaj() {
    nvs_handle_t h;
    size_t n = sizeof(u);
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "os", &u, &n) == ESP_OK && n == sizeof(u) && u.magic == DOM_MAGIC;
      nvs_close(h);
    }
    if (!ok) {
      memset(&u, 0, sizeof(u));
      u.magic = DOM_MAGIC;
    }
    gracze_();
    osoby_();
  }
  bool jest(int i) const { return i >= 0 && i < OSOB && u.o[i].imie[0]; }
  int serwisant() const {  // osoba z uprawnieniem i ustawionym PIN-em
    for (int i = 0; i < OSOB; i++)
      if (jest(i) && u.o[i].serwis && u.o[i].ma_pin) return i;
    return -1;
  }
  // kto korzysta z modułu: otwarty panel albo (na ekranie głównym) ostatnio zalogowany, do "Wyloguj"
  int zalogowany() const { return jest(osoba) ? osoba : jest(wyniki.gracz) ? wyniki.gracz : -1; }
  bool serwis() const { return jest(osoba) && u.o[osoba].serwis; }
  // imiona i PIN-y zmienia serwis; dopóki go nie ma, każdy (pierwsze ustawienie)
  bool moze_zmieniac() const { return serwis() || serwisant() < 0; }
  bool zamkniete(int ekran) const {
    if (!u.blokada || serwis() || serwisant() < 0) return false;
    #ifdef Z_REK_OT
    if (ekran == E_KAFLE || ekran == E_KAFNAZWA || ekran == E_EKRANY || ekran == E_KOMPDOD) return true;
    #endif
    #ifdef Z_LICZNIK
    if (ekran >= E_LICPROFIL && ekran <= E_LICSYG) return true;
    #endif
    switch (ekran) {
      case E_USTAWIENIA: case E_FUNKCJA: case E_WIFI: case E_MONITOR: case E_MONPLIKI: case E_MAG: case E_PODLACZ: case E_WPS: case E_KOPIA: case E_URZ: case E_URZ1: case E_WEJ: case E_WEJNOGI: case E_WEJ1: case E_WYJ: case E_WYJ1: case E_OBS: case E_OBS1: case E_DHT8: case E_DHT81: return true;
      default: return false;
    }
  }

  // tryb dla dzieci: zegar, pogoda, gry i domownicy; reszta po PIN-ie serwisu. Bez serwisu nie działa,
  // bo nie dałoby się go wyłączyć
  bool dzieci() const { return u.dzieci && !serwis() && serwisant() >= 0; }
  static bool dla_dzieci(int ekran) {
    switch (ekran) {
      case E_MENU: case E_GRY: case E_POGODA: case E_DOM: case E_PIN: case E_PANEL: return true;
      default: return false;
    }
  }
  static bool akcja_dla_dzieci(int a) {
    return (a >= A_GRY && a <= A_GRA_WYLOGUJ) || (a >= A_DOM && a <= A_DOM_WYLOGUJ && a != A_DOM_SERWIS) ||
           (a >= A_DOM_OSOBA0 && a < A_PANEL_N0) || a == A_MENU || a == A_PROGNOZA || a == A_WSTECZ || a == A_POWROT;
  }
  void dzieci_zmien() {
    u.dzieci = !u.dzieci;
    zapisz_();
  }

  // ---- ustawianie (ekran serwisu, akcje Home Assistanta) ----
  bool ustaw_osobe(int i, const std::string &imie, int serwis = -1) {
    if (i < 0 || i >= OSOB) return false;
    Domownik &o = u.o[i];
    const std::string x = pogoda::bez_ogonkow(imie);
    if (x.empty()) oproznij_(i);
    else {
      memset(o.imie, 0, sizeof(o.imie));
      strncpy(o.imie, x.c_str(), sizeof(o.imie) - 1);
      if (serwis >= 0) o.serwis = serwis;
    }
    const bool ok = zapisz_();
    wyniki.zmiana(i);  // inne moduły: nowe imię albo osoba usunięta z rankingu
    if (ok) osoby.zmiana(i);
    return ok;
  }
  bool kasuj_pin(int i) {
    if (!jest(i)) return false;
    u.o[i].ma_pin = 0;
    memset(u.o[i].skrot, 0, sizeof(u.o[i].skrot));
    if (osoba == i) wyloguj();
    if (wyniki.gracz == i) gracz_zmien(-1);
    if (!zapisz_()) return false;
    osoby.zmiana(i);
    return true;
  }
  void wspolne_zmien() {
    u.osobno = !u.osobno;
    osoby.wspolne = !u.osobno;
    osoby.oglos = true;
    zapisz_();
  }
  void blokada_zmien() {
    u.blokada = !u.blokada;
    zapisz_();
  }
  bool ustaw_przycisk(int i, int nr, const std::string &napis, const std::string &encja) {
    if (!jest(i) || nr < 0 || nr >= PRZYCISKOW || (!encja.empty() && !dom_encja_ok(encja))) return false;
    auto p = przyciski(i);  // oba puste = usunięcie
    DomPrzycisk &x = p[nr];
    memset(&x, 0, sizeof(x));
    strncpy(x.encja, encja.c_str(), sizeof(x.encja) - 1);
    const std::string n = pogoda::bez_ogonkow(napis.empty() && !encja.empty() ? encja.substr(encja.find_first_of(".:") + 1) : napis);
    strncpy(x.napis, n.c_str(), sizeof(x.napis) - 1);
    if (!zapisz_przyciski_(i, p.get())) return false;
    osoby.zmiana(i);
    return true;
  }
  bool nazwij(int nr, const std::string &napis) {  // z ekranu: encja zostaje
    if (!jest(osoba) || nr < 0 || nr >= PRZYCISKOW) return false;
    const std::string e = przyciski(osoba)[nr].encja;
    return ustaw_przycisk(osoba, nr, napis, e);
  }
  std::unique_ptr<DomPrzycisk[]> przyciski(int i) const {
    auto p = std::make_unique<DomPrzycisk[]>(PRZYCISKOW);
    size_t n = sizeof(DomPrzycisk) * PRZYCISKOW;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READONLY, &h) == ESP_OK) {
      if (nvs_get_blob(h, klucz_(i).c_str(), p.get(), &n) != ESP_OK || n != sizeof(DomPrzycisk) * PRZYCISKOW)
        memset((void *) p.get(), 0, sizeof(DomPrzycisk) * PRZYCISKOW);
      nvs_close(h);
    }
    for (int k = 0; k < PRZYCISKOW; k++) p[k].napis[sizeof(p[k].napis) - 1] = p[k].encja[sizeof(p[k].encja) - 1] = 0;
    return p;
  }

  // ---- PIN ----
  void zacznij(int i, int otworz = 0) {
    wybrany_ = i;
    cel = otworz;
    bufor_.clear();
    uwaga_.clear();
    etap = u.o[i].ma_pin ? PIN : NOWY;
  }
  void zmien_pin() {
    if (!jest(osoba)) return;
    zacznij(osoba);
    etap = NOWY;
  }
  // cyfra 0-9 albo 10 = skasuj; true = wpuszczony
  bool cyfra(int c, uint32_t ms) {
    if (!jest(wybrany_)) return false;
    if (czeka_(ms)) return false;
    uwaga_.clear();
    if (c == 10) {
      if (!bufor_.empty()) bufor_.pop_back();
      return false;
    }
    if (c < 0 || c > 9) return false;
    bufor_ += (char) ('0' + c);
    if (bufor_.size() < 4) return false;
    std::string p;
    p.swap(bufor_);
    Domownik &o = u.o[wybrany_];
    if (etap == NOWY) {
      pierwszy_ = p;
      etap = POWTORZ;
      return false;
    }
    if (etap == POWTORZ) {
      const bool zgodne = p == pierwszy_;
      pierwszy_.clear();
      if (!zgodne) {
        etap = NOWY;
        uwaga_ = TL("Inny niz pierwszy, od nowa");
        return false;
      }
      const uint32_t s = esp_random();
      memcpy(o.sol, &s, sizeof(o.sol));
      licz_(o.sol, p, o.skrot);
      o.ma_pin = 1;
      if (zapisz_()) osoby.zmiana(wybrany_);
      return wpusc_();
    }
    uint8_t x[8], rozne = 0;
    licz_(o.sol, p, x);
    for (int i = 0; i < 8; i++) rozne |= x[i] ^ o.skrot[i];
    if (!rozne) return wpusc_();
    uwaga_ = TL("Zly PIN");
    if (++bledy_ >= 5) {  // po 5 pomyłkach minuta przerwy
      bledy_ = 0;
      stop_od_ = ms ? ms : 1;
    }
    return false;
  }
  void wyloguj() { osoba = -1; }
  // gracz (wyniki.h) zostaje po powrocie na ekran główny i po restarcie
  void gracz_zmien(int i) {
    if (wyniki.gracz == i) return;
    wyniki.gracz = i;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_i8(h, "gracz", i) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }

  // ---- stan urządzeń z Home Assistanta ----
  // (obserwowane od startu; po zmianie encji albo osoby na tym miejscu kolor wraca po restarcie)
  void obserwuj(int i, int nr) { obs_[i] |= 1 << nr; }
  void stan(int i, int nr, bool wl) {
    if (!(obs_[i] >> nr & 1)) return;
    if (wl) wl_[i] |= 1 << nr;
    else wl_[i] &= ~(1 << nr);
  }

  // ---- ekrany ----
  void buduj_osoby(lv_obj_t *l) {
    lv_obj_t *r = nullptr;
    int n = 0;
    if (pogoda::pokaz) {  // pokaz.h: zmyślone osoby
      static const char *const O[4] = {LV_SYMBOL_SETTINGS "  Ola", "Tomek", "Zosia", "Babcia"};
      for (int i = 0; i < 4; i++) {
        if (i % 2 == 0) r = u_rzad(l, 48);
        lv_obj_set_size(u_przycisk(r, O[i], akcja_cb, LV_EVENT_CLICKED, A_NIC, i ? 0 : 0x1E88E5, &lv_font_montserrat_16), 150, 48);
      }
      return;
    }
    for (int i = 0; i < OSOB; i++) {
      if (!jest(i)) continue;
      if (n++ % 2 == 0) r = u_rzad(l, 48);
      lv_obj_set_size(u_przycisk(r, (std::string(u.o[i].serwis ? LV_SYMBOL_SETTINGS "  " : "") + u.o[i].imie).c_str(), akcja_cb, LV_EVENT_CLICKED, A_DOM_OSOBA0 + i, i == zalogowany() ? 0x1E88E5 : 0, &lv_font_montserrat_16), 150, 48);
    }
    if (!n) u_napis(l, "Nie ma jeszcze zadnej osoby.\nPierwsza dodana jest serwisem.", &lv_font_montserrat_14, 0xC8D0D8);
    if (n < OSOB && serwisant() < 0) u_przycisk_szer(l, "Osoby i serwis", LV_EVENT_CLICKED, A_DOM_SERWIS, 0);
  }
  void buduj_pin(lv_obj_t *l) {
    kui.a[0] = u_napis(l, "", &lv_font_montserrat_16, 0xFFFFFF);
    static const char *const T[12] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", LV_SYMBOL_CLOSE, "0", LV_SYMBOL_BACKSPACE};
    lv_obj_t *r = nullptr;
    for (int i = 0; i < 12; i++) {
      if (i % 3 == 0) r = u_rzad(l, 38);
      const int a = i == 9 ? (int) A_WSTECZ : A_CYFRA0 + (i == 11 ? 10 : i == 10 ? 0 : i + 1);
      lv_obj_set_size(u_przycisk(r, T[i], akcja_cb, LV_EVENT_CLICKED, a, i == 9 ? 0xB23A3A : 0, &lv_font_montserrat_20), 98, 38);
    }
    odswiez_pin();
  }
  void odswiez_pin() {
    if (!kui.a[0]) return;
    const uint32_t ms = esphome::millis();
    std::string t = etap == NOWY ? TL("Wymysl PIN:  ") : etap == POWTORZ ? TL("Powtorz PIN:  ") : "PIN:  ";
    for (int i = 0; i < 4; i++) t += i < (int) bufor_.size() ? "* " : "_ ";
    if (czeka_(ms)) t = esphome::str_sprintf("Za duzo pomylek, czekaj %u s", (unsigned) ((60000 - (ms - stop_od_)) / 1000 + 1));
    else if (!uwaga_.empty() && bufor_.empty()) t = uwaga_;
    u_txt(kui.a[0], t);
  }
  bool wybrany_jest() const { return jest(wybrany_); }
  const char *tytul_pin() const { return jest(wybrany_) ? u.o[wybrany_].imie : "PIN"; }
  const char *tytul_panel() const { return pogoda::pokaz ? "Ola" : jest(osoba) ? u.o[osoba].imie : "Panel"; }
  void buduj_panel(lv_obj_t *l) {
    for (auto &k : kaf_) k = nullptr;
    if (pogoda::pokaz) {
      static const char *const K[PRZYCISKOW] = {"Lampa", "Rolety", "Muzyka", "Choinka", "Ogrod", "Kino", "Biurko", "Wiatrak", "Dobranoc"};
      lv_obj_t *r = nullptr;
      for (int i = 0; i < PRZYCISKOW; i++) {
        if (i % 3 == 0) r = u_rzad(l, 48);
        lv_obj_set_size(u_przycisk(r, TL(K[i]), akcja_cb, LV_EVENT_CLICKED, A_NIC, i == 0 || i == 3 ? 0x1E88E5 : 0), 98, 48);
      }
      return;
    }
    if (!jest(osoba)) return;
    auto p = przyciski(osoba);
    lv_obj_t *r = nullptr;
    for (int i = 0; i < PRZYCISKOW; i++) {
      if (i % 3 == 0) r = u_rzad(l, 48);
      const bool pusty = !p[i].napis[0] && !p[i].encja[0];
      lv_obj_t *b = u_przycisk(r, pusty ? "+" : p[i].napis, akcja_cb, LV_EVENT_SHORT_CLICKED, A_PANEL0 + i, 0x37474F, &lv_font_montserrat_14);
      lv_obj_add_event_cb(b, akcja_cb, LV_EVENT_LONG_PRESSED, (void *) (intptr_t) (A_PANEL_N0 + i));
      lv_obj_set_size(b, 98, 48);
      if (pusty) lv_obj_set_style_opa(b, LV_OPA_50, 0);
      if (lv_obj_t *t = lv_obj_get_child(b, 0)) {
        lv_obj_set_width(t, 90);
        lv_label_set_long_mode(t, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(t);
      }
      kaf_[i] = pusty ? nullptr : b;
    }
    static const Przycisk P[3] = {{"Zmien PIN", A_DOM_PIN, 0}, {"Wyloguj", A_DOM_WYLOGUJ, 0}, {"Serwis", A_DOM_SERWIS, 0}};
    u_menu(l, P, serwis() ? 3 : 2);
    odswiez_panel();
  }
  void odswiez_panel() {
    if (!jest(osoba)) return;
    for (int i = 0; i < PRZYCISKOW; i++)
      if (kaf_[i]) u_przycisk_kolor(kaf_[i], wl_[osoba] >> i & 1 ? 0x1E88E5 : 0x37474F);
  }
  void buduj_serwis(lv_obj_t *l) {
    if (!moze_zmieniac()) return;
    static const Przycisk P[9] = {{"Funkcja", A_FUNKCJA, 0}, {"Siec Wi-Fi", A_WIFI, 0}, {"Podlaczenia", A_PODLACZ, 0},
                                  {"Magistrala", A_MAG, 0}, {"Urzadzenia", A_URZ, 0}, {"Kopia", A_KOPIA, 0},
                                  {"Ustawienia", A_USTAWIENIA, 0}, {"Info", A_INFO, 0}, {"Restart", A_RESTART, 0xB23A3A}};
    u_menu(l, P, 9);
    if (serwisant() >= 0)
      u_przycisk_szer(l, u.blokada ? "Ustawienia tylko z PIN-em: TAK" : "Ustawienia tylko z PIN-em: NIE", LV_EVENT_CLICKED, A_DOM_BLOKADA, u.blokada ? 0x1E88E5 : 0);
    if (serwisant() >= 0)
      u_przycisk_szer(l, u.dzieci ? "Tryb dla dzieci: TAK" : "Tryb dla dzieci: NIE", LV_EVENT_CLICKED, A_DOM_DZIECI, u.dzieci ? 0x1E88E5 : 0);
    u_przycisk_szer(l, u.osobno ? "Osoby wspolne z innymi modulami: NIE" : "Osoby wspolne z innymi modulami: TAK", LV_EVENT_CLICKED, A_DOM_WSPOLNE, u.osobno ? 0 : 0x1E88E5);
    if (osoby.pelno) u_napis(l, "Lista pelna: ktos z innego modulu sie nie zmiescil", &lv_font_montserrat_12, 0xFFB74D);
    u_napis(l, "OSOBY (Skasuj PIN: przytrzymac)", &lv_font_montserrat_12, 0xFFD166);
    for (int i = 0; i < OSOB; i++) {
      lv_obj_t *r = u_rzad(l, 32);
      lv_obj_set_size(u_przycisk(r, jest(i) ? u.o[i].imie : "+ dodaj", akcja_cb, LV_EVENT_CLICKED, A_DOM_IMIE0 + i, 0, &lv_font_montserrat_14), 180, 32);
      if (jest(i) && u.o[i].ma_pin)
        lv_obj_set_size(u_przycisk(r, "Skasuj PIN", akcja_cb, LV_EVENT_LONG_PRESSED, A_DOM_KASUJ0 + i, 0xB23A3A, &lv_font_montserrat_12), 118, 32);
      if (!jest(i)) break;  // jedno wolne miejsce wystarczy
    }
  }

 private:
  static std::string klucz_(int i, char c = 'p') { return c + std::to_string(i); }
  static void gracze_();
  static void osoby_();
  bool zapisz_przyciski_(int i, const DomPrzycisk *p) {
    auto stare = przyciski(i);  // zmieniona encja: jej stanu jeszcze nie obserwujemy
    for (int k = 0; k < PRZYCISKOW; k++)
      if (strcmp(stare[k].encja, p[k].encja)) obs_[i] &= ~(1 << k), wl_[i] &= ~(1 << k);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_blob(h, klucz_(i).c_str(), p, sizeof(DomPrzycisk) * PRZYCISKOW);
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e == ESP_OK;
  }
  void oproznij_(int i) {  // zapis listy robi wołający
    memset(&u.o[i], 0, sizeof(u.o[i]));
    obs_[i] = wl_[i] = 0;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) == ESP_OK) {
      nvs_erase_key(h, klucz_(i).c_str());
      nvs_erase_key(h, klucz_(i, 'g').c_str());  // nowa osoba na tym miejscu zaczyna od zera
      nvs_commit(h);
      nvs_close(h);
    }
    if (osoba == i) wyloguj();
    if (wyniki.gracz == i) gracz_zmien(-1);
  }
  // osoba przyszła z innego modułu (osoby.h); nullptr = usunięta
  bool z_sieci_(int i, const OsobaDane *d) {
    if (!d) {
      oproznij_(i);
      const bool ok = zapisz_();
      wyniki.zmiana(i);
      return ok;
    }
    Domownik &o = u.o[i];
    const Domownik st = o;
    if (!zapisz_przyciski_(i, d->p)) return false;
    o = d->o;
    if (!zapisz_()) {
      o = st;
      return false;
    }
    const bool pin = st.ma_pin != o.ma_pin || memcmp(st.skrot, o.skrot, sizeof(o.skrot)) || memcmp(st.sol, o.sol, sizeof(o.sol));
    if (osoba == i && (pin || st.serwis != o.serwis)) wyloguj();
    if (wyniki.gracz == i && !o.ma_pin) gracz_zmien(-1);
    if (pin && wybrany_ == i) zacznij(i, cel);  // właśnie wpisywany PIN dotyczył starego
    if (st.imie[0] && strcmp(st.imie, o.imie)) wyniki.zmiana(i);
    return true;
  }
  bool zapisz_() {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_blob(h, "os", &u, sizeof(u));
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e == ESP_OK;
  }
  bool czeka_(uint32_t ms) {
    if (stop_od_ && ms - stop_od_ >= 60000) stop_od_ = 0;
    return stop_od_ != 0;
  }
  bool wpusc_() {
    osoba = wybrany_;
    if (!cel || cel == E_GRY) gracz_zmien(osoba);
    bledy_ = 0;
    bufor_.clear();
    return true;
  }
  static void licz_(const uint8_t *sol, const std::string &pin, uint8_t *wynik) {
    uint8_t x[32] = {};
    const auto *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    mbedtls_md_hmac(md, sol, 4, (const uint8_t *) pin.data(), pin.size(), x);
    for (int i = 0; i < 200; i++) {
      uint8_t y[32];
      mbedtls_md_hmac(md, sol, 4, x, sizeof(x), y);
      memcpy(x, y, sizeof(x));
    }
    memcpy(wynik, x, 8);
  }
  int wybrany_ = -1, bledy_ = 0;
  uint32_t stop_od_ = 0;
  std::string bufor_, pierwszy_, uwaga_;
  uint16_t wl_[OSOB] = {}, obs_[OSOB] = {};
  lv_obj_t *kaf_[PRZYCISKOW] = {};
};
inline Domownicy domownicy;
inline bool tryb_dzieci() { return domownicy.dzieci(); }

// tabele wyników obok imion i PIN-ów w pamięci trwałej
inline void Domownicy::gracze_() {
  wyniki.imie = [](int i) -> const char * { return domownicy.jest(i) ? domownicy.u.o[i].imie : ""; };
  wyniki.czytaj = [](int i, GraczDane &d) {
    nvs_handle_t h;
    size_t n = sizeof(d);
    memset(&d, 0, sizeof(d));  // krótszy zapis z v0.34-0.44 = nowe pola puste
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READONLY, &h) != ESP_OK) return false;
    const bool ok = nvs_get_blob(h, klucz_(i, 'g').c_str(), &d, &n) == ESP_OK && (n == sizeof(d) || n == GRACZ_044 || n == GRACZ_STARE);
    nvs_close(h);
    return ok;
  };
  wyniki.zapisz = [](int i, const GraczDane &d) {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_blob(h, klucz_(i, 'g').c_str(), &d, sizeof(d)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  };
  // kopie z innych modułów: "x" + moduł + miejsce; "wm" lista modułów, "wnr" numer własnych zmian
  static auto klucz_obcy = [](int m, int i) { return "x" + std::to_string(m) + std::to_string(i); };
  wyniki.czytaj_obcy = [](int m, int i, ObcyWynik &x) {
    nvs_handle_t h;
    size_t n = sizeof(x);
    memset(&x, 0, sizeof(x));
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READONLY, &h) != ESP_OK) return false;
    const bool ok = nvs_get_blob(h, klucz_obcy(m, i).c_str(), &x, &n) == ESP_OK && (n == sizeof(x) || n == OBCY_044 || n == OBCY_STARE);
    nvs_close(h);
    return ok;
  };
  wyniki.zapisz_obcy = [](int m, int i, const ObcyWynik *x) {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_blob(h, klucz_obcy(m, i).c_str(), x, sizeof(*x)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  };
  wyniki.zapisz_stan = [] {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u32(h, "wnr", wyniki.nr);
    nvs_set_blob(h, "wm", wyniki.modul, sizeof(wyniki.modul));
    nvs_commit(h);
    nvs_close(h);
  };
  nvs_handle_t h;
  int8_t g = -1;
  if (pogoda::pamiec.otworz("kolaj_dom", NVS_READONLY, &h) == ESP_OK) {
    nvs_get_i8(h, "gracz", &g);
    nvs_get_u32(h, "wnr", &wyniki.nr);
    size_t n = sizeof(wyniki.modul);
    if (nvs_get_blob(h, "wm", wyniki.modul, &n) != ESP_OK || n % sizeof(wyniki.modul[0])) memset(wyniki.modul, 0, sizeof(wyniki.modul));
    for (auto &m : wyniki.modul) m[sizeof(m) - 1] = 0;
    nvs_close(h);
  }
  wyniki.gracz = domownicy.jest(g) ? g : -1;
  if (!wyniki.nr) wyniki.nr = 1;
  wyniki.do_wyslania = (1 << GRACZY) - 1;  // po starcie: przedstaw swoje i poproś o cudze
  wyniki.pytaj = true;
}
// wspólni domownicy: stan wymiany pod "oz"
inline void Domownicy::osoby_() {
  osoby.los = [] { return (uint32_t) esp_random(); };
  osoby.czytaj = [](int i, OsobaDane &d) {
    if (!domownicy.jest(i)) return false;
    d.o = domownicy.u.o[i];
    auto p = domownicy.przyciski(i);
    memcpy((void *) d.p, p.get(), sizeof(d.p));
    return true;
  };
  osoby.wstaw = [](int i, const OsobaDane *d) { return domownicy.z_sieci_(i, d); };
  osoby.zapisz_stan = [] {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_dom", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_blob(h, "oz", &osoby.s, sizeof(osoby.s)) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  };
  nvs_handle_t h;
  size_t n = sizeof(osoby.s);
  if (pogoda::pamiec.otworz("kolaj_dom", NVS_READONLY, &h) == ESP_OK) {
    if (nvs_get_blob(h, "oz", &osoby.s, &n) != ESP_OK || n != sizeof(osoby.s)) osoby.s = {};
    nvs_close(h);
  }
  osoby.wspolne = !domownicy.u.osobno;
  osoby.start();
}
static_assert(GRACZY == OSOB, "wyniki.h: tyle samo graczy, ile osób");

}  // namespace kolaj
