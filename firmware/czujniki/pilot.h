// Bociek – pilot kieszonkowy: do 9 pozycji, które przełączają urządzenia w Home Assistancie.
// Lista jest tylko w pamięci modułu; ustawia ją akcja Home Assistanta esphome.<moduł>_pilot_przycisk.
// Naciśnięcie bez połączenia (np. zaraz po obudzeniu) czeka na Home Assistanta do 30 s.
// Licencja: GPL-3.0. Projekt: https://morock.github.io/sterowniki/
#pragma once
#include <cstring>
#include <string>
#include "nvs.h"
#include "tekran.h"

namespace pil {
static const int POZYCJI = 9;
struct Pozycja {
  char napis[32], encja[48];
};
static const uint32_t MAGIC = 0x50494C31;  // "PIL1"

// jaka akcja Home Assistanta pasuje do encji (jak w panelach domowników, moduly/domownicy.h)
inline const char *akcja(const std::string &encja) {
  const std::string d = encja.substr(0, encja.find('.'));
  if (d == "scene") return "scene.turn_on";
  if (d == "script") return "script.turn_on";
  if (d == "button") return "button.press";
  if (d == "input_button") return "input_button.press";
  return "homeassistant.toggle";
}
inline bool encja_ok(const std::string &e) {
  const size_t k = e.find('.');
  if (e.size() >= sizeof(Pozycja::encja) || k == std::string::npos || !k || k + 1 >= e.size()) return false;
  for (char c : e)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.')) return false;
  return true;
}

class Pilot {
 public:
  struct Zapis {
    uint32_t magic;
    Pozycja p[POZYCJI];
  } z{};
  int8_t stan[POZYCJI];  // -1 = nieznany
  int wybrany = 0;       // numer pozycji w z.p
  int czeka = -1;        // naciśnięta, jeszcze niewysłana

  void wczytaj() {
    memset(stan, -1, sizeof(stan));
    nvs_handle_t h;
    size_t n = sizeof(z);
    bool ok = false;
    if (nvs_open("bociek_pil", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "p", &z, &n) == ESP_OK && n == sizeof(z) && z.magic == MAGIC;
      nvs_close(h);
    }
    if (!ok) memset(&z, 0, sizeof(z)), z.magic = MAGIC;
    for (auto &p : z.p) p.napis[sizeof(p.napis) - 1] = p.encja[sizeof(p.encja) - 1] = 0;
    popraw_();
  }
  bool jest(int i) const { return i >= 0 && i < POZYCJI && z.p[i].encja[0]; }
  int ile() const {
    int n = 0;
    for (int i = 0; i < POZYCJI; i++) n += jest(i);
    return n;
  }
  // pusta encja = usunięcie
  bool ustaw(int nr, const std::string &napis, const std::string &encja) {
    if (nr < 0 || nr >= POZYCJI || (!encja.empty() && !encja_ok(encja))) return false;
    Pozycja &p = z.p[nr];
    memset(&p, 0, sizeof(p));
    stan[nr] = -1;
    if (czeka == nr) czeka = -1;
    if (!encja.empty()) {
      strncpy(p.encja, encja.c_str(), sizeof(p.encja) - 1);
      std::string n = napis.empty() ? encja.substr(encja.find('.') + 1) : napis;
      size_t k = std::min(n.size(), sizeof(p.napis) - 1);
      while (k < n.size() && k && (n[k] & 0xC0) == 0x80) k--;  // nie ucinaj w środku polskiej litery
      memcpy(p.napis, n.data(), k);
    }
    popraw_();
    nvs_handle_t h;
    if (nvs_open("bociek_pil", NVS_READWRITE, &h) != ESP_OK) return false;
    esp_err_t e = nvs_set_blob(h, "p", &z, sizeof(z));
    if (e == ESP_OK) e = nvs_commit(h);
    nvs_close(h);
    return e == ESP_OK;
  }
  bool nastepny() {  // false = lista pusta
    if (!ile()) return false;
    do wybrany = (wybrany + 1) % POZYCJI;
    while (!jest(wybrany));
    return true;
  }
  void nacisnij(uint32_t ms) {
    if (!jest(wybrany) || czeka >= 0) return;
    czeka = wybrany;
    od_ = ms;
    info_.clear();
  }
  // co 200 ms; numer pozycji do wysłania albo -1
  int wyslij(bool ha, uint32_t ms) {
    if (!ha) ha_od_ = 0;
    else if (!ha_od_) ha_od_ = ms | 1;
    if (!info_.empty() && ms - info_od_ > 3000) info_.clear();
    if (czeka < 0) return -1;
    if (ha_od_ && ms - ha_od_ > 1000) {  // HA zgłasza się po akcje chwilę po połączeniu
      const int n = czeka;
      czeka = -1;
      powiedz_("Wysłane", ms);
      return n;
    }
    if (ms - od_ > 30000) czeka = -1, powiedz_("Brak Home Assistanta", ms);
    return -1;
  }
  void rysuj(tek::Display &it, tek::Font *f) const {
    using namespace tek;
    const int n = ile();
    if (!n) {
      it.print(120, 40, f, SZARY, TextAlign::TOP_CENTER, "Lista jest pusta. Ustawisz ją");
      it.print(120, 58, f, SZARY, TextAlign::TOP_CENTER, "w Home Assistancie: akcja");
      it.print(120, 76, f, NIEBIESKI, TextAlign::TOP_CENTER, "pilot_przycisk");
      return;
    }
    int k = 0, nr = 0;  // k = który z kolei jest wybrany
    for (int i = 0; i < wybrany; i++) k += jest(i);
    const int od = std::max(0, std::min(k - 1, n - 4));
    for (int i = 0; i < POZYCJI; i++) {
      if (!jest(i)) continue;
      const int w = nr++ - od;
      if (w < 0 || w > 3) continue;
      const int y = 23 + w * 22;
      if (i == wybrany) it.filled_rectangle(0, y, 240, 21, Color(16, 60, 110));
      it.print(8, y + 2, f, z.p[i].napis);
      if (stan[i] >= 0) it.print(232, y + 2, f, stan[i] ? ZIELONY : SZARY, TextAlign::TOP_RIGHT, stan[i] ? "wł." : "wył.");
    }
    if (czeka >= 0) it.print(120, 116, f, ZOLTY, TextAlign::TOP_CENTER, "Łączę z Home Assistantem...");
    else if (!info_.empty()) it.print(120, 116, f, ZIELONY, TextAlign::TOP_CENTER, info_.c_str());
    else {
      it.print(4, 116, f, SZARY, "lewy: przełącz");
      it.print(236, 116, f, SZARY, TextAlign::TOP_RIGHT, "prawy: następny");
    }
  }

 private:
  void popraw_() {
    for (int i = 0; i < POZYCJI && !jest(wybrany); i++) wybrany = i;
  }
  void powiedz_(const char *t, uint32_t ms) { info_ = t, info_od_ = ms; }
  uint32_t od_ = 0, ha_od_ = 0, info_od_ = 0;
  std::string info_;
};
static Pilot pilot;
}  // namespace pil
