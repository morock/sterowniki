// =====================================================================
//  Zapamiętane przyciski pilotów 433 MHz: skanowanie, nazwa, przypisana czynność, menu na LCD.
//  Bez zależności od ESPHome - da się sprawdzić na komputerze (narzedzia/test_piloty.cpp).
//
//  LCD: strona "Piloty", środek = lista; "Nowy przycisk" czeka 30 s na pilota.
//  Kody stałe każdy w pobliżu może podsłuchać i nadać: nie do bram, zamków ani ogrzewania.
// =====================================================================
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include "lcd_menu.h"

namespace rf433 {

struct Kod {
  uint64_t kod = 0;
  uint8_t bity = 0, protokol = 0;
  bool operator==(const Kod &b) const { return kod == b.kod && bity == b.bity && protokol == b.protokol; }
};
inline std::string kod_txt(uint64_t k) {
  char t[24];
  snprintf(t, sizeof(t), "%llu", (unsigned long long) k);
  return t;
}

// 1-16 = przełącz wyjście o tym numerze
enum Cel : uint8_t { C_NIC = 0, C_WIETRZENIE = 17, C_BOOST, C_BIEG, C_ENCJA };

struct Przycisk {
  uint64_t kod;               // 0 = wolne miejsce
  uint8_t bity, protokol, cel;
  char nazwa[17], encja[48];  // encja zostaje zapisana także, gdy wybrany jest inny cel
};

// jaka akcja Home Assistanta pasuje do encji (jak w pilot.h)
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
  if (e.size() >= sizeof(Przycisk::encja) || k == std::string::npos || !k || k + 1 >= e.size()) return false;
  for (char c : e)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '.')) return false;
  return true;
}
// LCD nie ma polskich liter
inline std::string bez_ogonkow(const std::string &s) {
  static const char *const Z[][2] = {{"ą", "a"}, {"ć", "c"}, {"ę", "e"}, {"ł", "l"}, {"ń", "n"}, {"ó", "o"}, {"ś", "s"}, {"ź", "z"}, {"ż", "z"},
                                     {"Ą", "A"}, {"Ć", "C"}, {"Ę", "E"}, {"Ł", "L"}, {"Ń", "N"}, {"Ó", "O"}, {"Ś", "S"}, {"Ź", "Z"}, {"Ż", "Z"}};
  std::string w;
  for (size_t i = 0; i < s.size();) {
    bool byl = false;
    for (const auto &z : Z)
      if (!s.compare(i, 2, z[0])) w += z[1], i += 2, byl = true;
    if (byl) continue;
    if (s[i] >= 32 && s[i] < 127) w += s[i];
    i++;
  }
  return w;
}

static const char *const NAZWY[] = {"Lampa", "Gniazdko", "Wlacz", "Wylacz", "Gora", "Dol", "Dzwonek", "Drzwi",
                                    "Okno", "Ruch", "Zalanie", "Wentylator", "Wietrzenie", "Pompa", "Podlewanie"};
static const int NAZW = sizeof(NAZWY) / sizeof(NAZWY[0]);

class Piloty {
 public:
  static const int ILE = 24;
  static const uint32_t MAGIC = 0x50525031;  // "PRP1"
  static const uint32_t CZAS_SKANU = 30000;
  struct Zapis {
    uint32_t magic;
    Przycisk p[ILE];
  } z{};
  std::vector<uint8_t> cele{C_NIC};                  // co można wybrać na LCD (bez encji)
  std::function<void(const Zapis &)> zapisz;
  std::function<void(const Przycisk &)> wykonaj;     // wykonanie przypisanej czynności
  std::function<void(const Kod &)> nadaj;

  void wczytany(bool ok) {  // po odczycie z pamięci
    if (!ok || z.magic != MAGIC) memset((void *) &z, 0, sizeof(z)), z.magic = MAGIC;
    for (auto &p : z.p) p.nazwa[sizeof(p.nazwa) - 1] = p.encja[sizeof(p.encja) - 1] = 0;
  }
  int ile() const {
    int n = 0;
    for (const auto &p : z.p) n += p.kod != 0;
    return n;
  }
  int znajdz(const Kod &k) const {
    for (int i = 0; i < ILE; i++)
      if (k.kod && z.p[i].kod == k.kod && z.p[i].bity == k.bity && z.p[i].protokol == k.protokol) return i;
    return -1;
  }
  std::string nazwa(const Kod &k) const {  // pusta = obcy
    const int i = znajdz(k);
    return i < 0 ? std::string() : std::string(z.p[i].nazwa);
  }

  // kod z radia (już sprawdzony powtórką); true = znany
  bool odebrany(const Kod &k, uint32_t ms) {
    int i = znajdz(k);
    if (skanuje(ms)) {  // przy skanowaniu przycisk niczego nie uruchamia
      skan_ = false;
      if (i < 0) i = dodaj_(k);
      if (i >= 0) edycja_(i);
      return i >= 0;
    }
    if (i < 0) return false;
    if (z.p[i].cel != C_NIC && wykonaj) wykonaj(z.p[i]);
    return true;
  }

  // z Home Assistanta: cel = "" (tylko zdarzenie), "wyjscie 7", "wietrzenie", "boost", "bieg" albo encja; false = błąd
  bool ustaw(const Kod &k, const std::string &nazwa, const std::string &cel) {
    uint8_t c = C_NIC;
    if (cel.find('.') != std::string::npos) {
      if (!encja_ok(cel)) return false;
      c = C_ENCJA;
    } else if (!cel.empty()) {
      for (uint8_t x : cele)
        if (x != C_NIC && cel == cel_slowo_(x)) c = x;
      if (c == C_NIC) return false;
    }
    int i = znajdz(k);
    if (i < 0) i = dodaj_(k);
    if (i < 0) return false;
    if (!nazwa.empty()) nazwij_(z.p[i], bez_ogonkow(nazwa));
    z.p[i].cel = c;
    if (c == C_ENCJA) strncpy(z.p[i].encja, cel.c_str(), sizeof(z.p[i].encja) - 1);
    zapisz_();
    return true;
  }
  bool usun(const Kod &k) {
    const int i = znajdz(k);
    if (i < 0) return false;
    memset((void *) &z.p[i], 0, sizeof(Przycisk));
    zapisz_();
    return true;
  }

  std::string cel_txt(const Przycisk &p) const {
    if (p.cel >= 1 && p.cel <= 16) return "wyjscie " + std::to_string(p.cel);
    return p.cel == C_WIETRZENIE ? "wietrzenie" : p.cel == C_BOOST ? "boost" : p.cel == C_BIEG ? "nast. bieg" : p.cel == C_ENCJA ? "encja HA" : "zdarzenie";
  }

  // ---- LCD ----
  bool skanuje(uint32_t ms) const { return skan_ && ms - skan_od_ < CZAS_SKANU; }
  void skanuj(uint32_t ms) { skan_ = true, skan_od_ = ms; }
  // każdy klawisz przerywa skanowanie
  void przerwij() { skan_ = false; }
  void ekran(std::string *w, uint32_t ms) const {
    w[0] = lcd::dwa("Nowy przycisk", std::to_string((CZAS_SKANU - (ms - skan_od_)) / 1000) + " s", lcd::SZER);
    w[1] = "Nacisnij pilota";
    w[2] = "i przytrzymaj 1 s";
    w[3] = "klawisz = przerwij";
  }
  void lista() {
    std::vector<lcd::Opcja> o;
    o.push_back({ile() < ILE ? "+ Nowy przycisk" : "Lista jest pelna", {}, {}, [this] {
      if (ile() < ILE) skanuj(zegar());
    }, {}});
    for (int i = 0; i < ILE; i++)
      if (z.p[i].kod) o.push_back({z.p[i].nazwa, {}, {}, [this, i] { edycja_(i); }, {}});
    lcd::menu.otworz(lcd::tekst("Piloty %d/%d", ile(), ILE), o, {});
  }
  std::function<uint32_t()> zegar;  // millis()

 private:
  void zapisz_() {
    if (zapisz) zapisz(z);
  }
  static void nazwij_(Przycisk &p, const std::string &n) {
    memset(p.nazwa, 0, sizeof(p.nazwa));
    strncpy(p.nazwa, n.c_str(), sizeof(p.nazwa) - 1);
  }
  static std::string cel_slowo_(uint8_t c) {
    return c <= 16 ? "wyjscie " + std::to_string(c) : c == C_WIETRZENIE ? "wietrzenie" : c == C_BOOST ? "boost" : "bieg";
  }
  int dodaj_(const Kod &k) {
    for (int i = 0; i < ILE; i++) {
      if (z.p[i].kod) continue;
      memset((void *) &z.p[i], 0, sizeof(Przycisk));
      z.p[i].kod = k.kod;
      z.p[i].bity = k.bity;
      z.p[i].protokol = k.protokol;
      nazwij_(z.p[i], "Przycisk " + std::to_string(i + 1));
      zapisz_();
      return i;
    }
    return -1;
  }
  void zmien_nazwe_(int i, int d) {  // "Przycisk N", potem gotowe nazwy; własną wpisuje się z Home Assistanta
    int n = 0;
    for (int j = 0; j < NAZW; j++)
      if (!strcmp(z.p[i].nazwa, NAZWY[j])) n = j + 1;
    n = (n + d + NAZW + 1) % (NAZW + 1);
    nazwij_(z.p[i], n ? std::string(NAZWY[n - 1]) : "Przycisk " + std::to_string(i + 1));
  }
  void zmien_cel_(int i, int d) {
    std::vector<uint8_t> c = cele;
    if (z.p[i].encja[0]) c.push_back(C_ENCJA);
    int n = 0;
    for (int j = 0; j < (int) c.size(); j++)
      if (c[j] == z.p[i].cel) n = j;
    z.p[i].cel = c[(n + d + (int) c.size()) % (int) c.size()];
  }
  void edycja_(int i) {
    kopia_ = z.p[i];
    auto koniec = [this, i](bool ok) {  // porzucona zmiana wraca do poprzedniej
      if (ok) kopia_ = z.p[i], zapisz_();
      else z.p[i] = kopia_;
    };
    auto nic = [] {};
    std::vector<lcd::Opcja> o;
    o.push_back({strlen(z.p[i].nazwa) <= 12 ? "Nazwa" : "", [this, i] { return std::string(z.p[i].nazwa); }, [this, i](int d) { zmien_nazwe_(i, d); }, {}, koniec});
    o.push_back({"Robi", [this, i] { return cel_txt(z.p[i]); }, [this, i](int d) { zmien_cel_(i, d); }, {}, koniec});
    o.push_back({"Sprobuj", {}, {}, [this, i] {
      if (z.p[i].cel != C_NIC && wykonaj) wykonaj(z.p[i]);
    }, {}});
    o.push_back({"Nadaj ten kod", {}, {}, [this, i] {
      Kod k;
      k.kod = z.p[i].kod, k.bity = z.p[i].bity, k.protokol = z.p[i].protokol;
      if (nadaj) nadaj(k);
    }, {}});
    o.push_back({"Kod", [this, i] { return kod_txt(z.p[i].kod); }, {}, nic, {}});
    o.push_back({lcd::tekst("%d b, protokol %d", z.p[i].bity, z.p[i].protokol), {}, {}, nic, {}});
    o.push_back({"Usun", {}, {}, [this, i] {
      std::vector<lcd::Opcja> t;
      t.push_back({"Nie, zostaw", {}, {}, [this, i] { edycja_(i); }, {}});
      t.push_back({"Tak, usun", {}, {}, [this, i] {
        memset((void *) &z.p[i], 0, sizeof(Przycisk));
        zapisz_();
        lista();
      }, {}});
      lcd::menu.otworz("Usunac?", t, [this, i] { edycja_(i); });
    }, {}});
    lcd::menu.otworz(lcd::tekst("Przycisk %d", i + 1), o, [this] { lista(); });
  }

  Przycisk kopia_{};
  bool skan_ = false;
  uint32_t skan_od_ = 0;
};
inline Piloty piloty;

}  // namespace rf433
