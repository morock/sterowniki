// =====================================================================
//  EspTool 2,8" - co pokazuje ekran główny, nazwy, budziki, sieci Wi-Fi, prognoza pieca
//
//  Funkcja modułu (co robi: liczy węgiel, pilnuje akwarium...) to "rola" z synchro.h.
//  Niezależnie od niej ekran główny pokazuje jedną z trzech rzeczy:
//    G_ZEGAR  - zegar z czujnikami, budzikami i stanem innych modułów,
//    G_ODCZYT - ekran wybranego modułu z sieci,
//    G_WLASNY - własna funkcja, a bez funkcji - własne czujniki.
//
//  Wszystko zapisywane w NVS ("kolaj_ekr"), bez encji Home Assistanta (oszczędność RAM).
//  Hasła Wi-Fi są tylko tutaj: nie trafiają do logu, Dziennika ani Home Assistanta.
// =====================================================================
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <ctime>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include "jezyk.h"
#include "nvs.h"
#include "pamiec.h"
#include "pogoda.h"
#include "dziennik.h"
#include "kociol.h"
#include "akwarium.h"

namespace kolaj {

enum Funkcja : uint8_t { F_ROLA, F_LICZNIK, F_SAMOCHOD };
enum Glowny : uint8_t { G_ZEGAR, G_ODCZYT, G_WLASNY };
enum PrawaZegara : uint8_t { Z_AUTO, Z_CZUJNIKI, Z_POGODA, Z_MODULY, Z_BUDZIKI, Z_ILE };
static const char *const PRAWA_TXT[Z_ILE] = {"auto", "czujniki", "pogoda", "moduly", "budziki"};
// do v0.45: po ilu minutach bez dotykania gaśnie ekran; teraz tylko do przejęcia starego ustawienia (oszczedzanie.h)
static const uint8_t GASNIE_MIN[5] = {60, 30, 10, 5, 2};
static const int BUDZIKOW = 5, MELODII = 4, SIECI = 3;

struct Budzik {
  uint8_t wl, g, m, dni;  // dni: bit 0 = poniedziałek ... bit 6 = niedziela, 0 = jeden raz
};
struct EkrUst {
  uint32_t magic;
  uint8_t glowny, odczyt;      // odczyt = rola wybranego modułu
  uint8_t prawa, czujnik;      // czujnik główny 0..5, 255 = pierwszy działający
  uint8_t bud_glos, bud_mel, drzemka, fun;  // drzemka w minutach, 0 = 10; fun: v0.87, funkcja modułu bez roli w sieci
  Budzik bud[BUDZIKOW];
  char nazwa[20], opis[32];
  char miasto[24];             // pogoda z internetu
  float lat, lon;
  char cz[pogoda::CZUJNIKI][12];  // własne nazwy czujników, puste = domyślne
  // v0.20 (zawsze dopisywać na końcu - starsze ustawienia wczytują się bez tego pola)
  char zrodlo[24];                // nazwa sieciowa modułu wybranego do odczytu
  uint8_t gasnie, gasnie_bat;     // v0.23: po jakim czasie gaśnie ekran (do v0.45, od v0.46 oszczedzanie.h)
  uint8_t klik, bez_okna;         // dźwięk dotknięcia; bez dużego okna ostrzeżeń
};
struct SiecWifi {
  char ssid[33], haslo[65];
};

class Uklad {
 public:
  EkrUst u{};
  SiecWifi sieci[SIECI] = {};

  // miasto puste = Warszawa
  void init(const char *nazwa, Glowny glowny, uint8_t odczyt, const char *miasto, float lat, float lon) {
    nvs_handle_t h;
    size_t rozm = sizeof(u);
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_ekr", NVS_READONLY, &h) == ESP_OK) {
      ok = nvs_get_blob(h, "ust", &u, &rozm) == ESP_OK && rozm >= offsetof(EkrUst, zrodlo) && u.magic == MAGIC;
      nvs_close(h);
    }
    if (!ok) {
      memset(&u, 0, sizeof(u));
      u.magic = MAGIC;
      u.glowny = glowny;
      u.odczyt = odczyt;
      u.czujnik = 255;
      u.bud_glos = 30;
      u.bez_okna = 1;  // v0.25: duże okno ostrzeżeń w nowym module wyłączone (włącza się w Alarmy)
      for (auto &b : u.bud) b = {0, 7, 0, 0x1F};
      ustaw(u.nazwa, sizeof(u.nazwa), pogoda::bez_ogonkow(nazwa));
      ustaw(u.miasto, sizeof(u.miasto), miasto[0] ? pogoda::bez_ogonkow(miasto) : std::string("Warszawa"));
      u.lat = miasto[0] ? lat : 52.23f;
      u.lon = miasto[0] ? lon : 21.01f;
    }
    u.nazwa[sizeof(u.nazwa) - 1] = u.opis[sizeof(u.opis) - 1] = u.miasto[sizeof(u.miasto) - 1] = 0;
    for (auto &c : u.cz) c[sizeof(c) - 1] = 0;
    u.zrodlo[sizeof(u.zrodlo) - 1] = 0;
    if (zmien_nazwe(z_instalacji("nazwa"))) {
      zapisz();
      z_instalacji_usun({"nazwa"});
    }
  }
  // v0.73: nazwa i sieć wpisane na stronie przed instalacją (strona/nvs.js zapisuje je we flashu razem z programem).
  // Przeniesione od razu do zwykłych ustawień i skasowane.
  static std::string z_instalacji(const char *klucz) {
    char b[65] = {};
    size_t rozm = sizeof(b);
    nvs_handle_t h;
    if (nvs_open("kolaj_start", NVS_READONLY, &h) != ESP_OK) return "";
    const bool ok = nvs_get_str(h, klucz, b, &rozm) == ESP_OK;
    nvs_close(h);
    return ok ? std::string(b) : std::string();
  }
  static void z_instalacji_usun(std::initializer_list<const char *> klucze) {
    nvs_handle_t h;
    if (nvs_open("kolaj_start", NVS_READWRITE, &h) != ESP_OK) return;
    for (auto *k : klucze) nvs_erase_key(h, k);
    nvs_commit(h);
    nvs_close(h);
  }
  // nazwa z panelu WWW, HA albo ze strony: bez polskich ogonków i znaków, których nie ma w czcionce ekranu
  static std::string czysta_nazwa(const std::string &t) {
    std::string s;
    for (char c : pogoda::bez_ogonkow(t))
      if (c >= 32 && c < 127 && (c != ' ' || !s.empty())) s += c;
    s.resize(std::min(s.size(), sizeof(EkrUst::nazwa) - 1));
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
  }
  bool zmien_nazwe(const std::string &t) {  // false = pusta, zostaje dotychczasowa
    const std::string n = czysta_nazwa(t);
    if (n.empty()) return false;
    ustaw(u.nazwa, sizeof(u.nazwa), n);
    zmien();
    return true;
  }
  // sieci są potrzebne wcześniej, przed startem Wi-Fi
  int wczytaj_sieci() {
    nvs_handle_t h;
    size_t rozm = sizeof(sieci);
    if (nvs_open("kolaj_wifi", NVS_READONLY, &h) == ESP_OK) {
      if (nvs_get_blob(h, "sieci", sieci, &rozm) != ESP_OK || rozm != sizeof(sieci)) memset(sieci, 0, sizeof(sieci));
      nvs_close(h);
    }
    const std::string nowa = z_instalacji("ssid");
    if (!nowa.empty() && dodaj_siec(nowa, z_instalacji("haslo"))) z_instalacji_usun({"ssid", "haslo"});
    int n = 0;
    for (auto &s : sieci) {
      s.ssid[sizeof(s.ssid) - 1] = s.haslo[sizeof(s.haslo) - 1] = 0;
      n += s.ssid[0] != 0;
    }
    return n;
  }
  bool dodaj_siec(const std::string &ssid, const std::string &haslo) {  // najnowsza na początku
    if (ssid.empty() || ssid.size() > 32 || haslo.size() > 64) return false;
    usun_siec_(ssid);
    for (int i = SIECI - 1; i > 0; i--) sieci[i] = sieci[i - 1];
    ustaw(sieci[0].ssid, sizeof(sieci[0].ssid), ssid);
    ustaw(sieci[0].haslo, sizeof(sieci[0].haslo), haslo);
    return zapisz_sieci_();
  }
  // v0.69: na wolne miejsce, bez ruszania sieci wpisanych na ekranie; false = lista pełna
  bool dopisz_siec(const std::string &ssid, const std::string &haslo) {
    if (ssid.empty() || ssid.size() > 32 || haslo.size() > 64) return false;
    for (auto &s : sieci) {
      if (ssid == s.ssid) return true;
      if (s.ssid[0]) continue;
      ustaw(s.ssid, sizeof(s.ssid), ssid);
      ustaw(s.haslo, sizeof(s.haslo), haslo);
      return zapisz_sieci_();
    }
    return false;
  }
  // v0.69: nazwa, pod którą moduł widzą inne moduły. Zapisana przy przejściu z programu domowego (przeniesienie.yaml),
  // inaczej nazwa urządzenia z końcówką adresu, bo dwa moduły z tym samym programem brały się nawzajem za siebie.
  static bool zapisz_nazwe_w_sieci(const char *nazwa) {
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_ekr", NVS_READWRITE, &h) != ESP_OK) return false;
    const bool ok = nvs_set_str(h, "siec", nazwa) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  }
  static std::string nazwa_w_sieci(const std::string &domyslna) {
    char b[24] = {};
    size_t rozm = sizeof(b);
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_ekr", NVS_READONLY, &h) != ESP_OK) return domyslna;
    const bool ok = nvs_get_str(h, "siec", b, &rozm) == ESP_OK && b[0];
    nvs_close(h);
    return ok ? std::string(b) : domyslna;
  }
  // sieć, z którą moduł właśnie się połączył: true = trzeba dopisać ją do listy albo poprawić hasło
  bool nowa_siec(const std::string &ssid, const std::string &haslo) const {
    if (ssid.empty()) return false;
    for (const auto &s : sieci)
      if (ssid == s.ssid) return haslo != s.haslo;
    return true;
  }
  // Kasuje sieć zapisaną osobno przez ESPHome (telefon, USB), bo po starcie zastępuje ona całą listę.
  // Tylko tę samą sieć i tylko wtedy, gdy lista z nią naprawdę leży we flashu.
  void skasuj_zapis_esphome(const std::string &ssid, const std::string &haslo, uint32_t hash) {
    if (ssid.empty()) return;
    nvs_handle_t h;
    bool trwale = false;
    {
      auto lista = std::unique_ptr<SiecWifi[]>(new SiecWifi[SIECI]());
      size_t rozm = sizeof(sieci);
      if (nvs_open("kolaj_wifi", NVS_READONLY, &h) != ESP_OK) return;
      if (nvs_get_blob(h, "sieci", lista.get(), &rozm) == ESP_OK && rozm == sizeof(sieci))
        for (int i = 0; i < SIECI; i++) trwale |= ssid == lista[i].ssid && haslo == lista[i].haslo;
      nvs_close(h);
    }
    if (!trwale || nvs_open("esphome", NVS_READWRITE, &h) != ESP_OK) return;
    bool zmiana = false;
    for (uint32_t klucz : {hash, (uint32_t) 88491487UL}) {  // klucze z WiFiComponent::setup()
      const std::string k = std::to_string(klucz);
      char z[33 + 65 + 1] = {};  // SavedWifiSettings: ssid[33], password[65]
      size_t rozm = 33 + 65;
      if (nvs_get_blob(h, k.c_str(), z, &rozm) == ESP_OK && rozm == 33 + 65 && ssid == z && haslo == z + 33)
        zmiana |= nvs_erase_key(h, k.c_str()) == ESP_OK;
    }
    if (zmiana) nvs_commit(h);
    nvs_close(h);
  }
  bool usun_siec(const std::string &ssid) {
    usun_siec_(ssid);
    return zapisz_sieci_();
  }
  bool zapisana(const std::string &ssid) const {
    for (const auto &s : sieci)
      if (s.ssid[0] && ssid == s.ssid) return true;
    return false;
  }

  static void ustaw(char *cel, size_t ile, const std::string &t) {
    memset(cel, 0, ile);
    strncpy(cel, t.c_str(), ile - 1);
  }
  void zmien() { zapis_za_ = 3; }
  void zapisz() {
    zapis_za_ = 0;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_ekr", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "ust", &u, sizeof(u));
    nvs_commit(h);
    nvs_close(h);
  }
  void tick() {
    if (zapis_za_ && --zapis_za_ == 0) zapisz();
  }
  // własne nazwy czujników zastępują nazwy z pliku yaml (po starcie i po każdej zmianie)
  void nazwy_czujnikow() {
    for (int i = 0; i < pogoda::CZUJNIKI; i++) {
      if (!domyslne_[i]) domyslne_[i] = pogoda::NAZWY[i];
      pogoda::NAZWY[i] = u.cz[i][0] ? u.cz[i] : TL(domyslne_[i]);
    }
  }

  // --- budziki ---
  // najbliższe włączenie budzika, 0 = wyłączony
  static time_t kiedy(const Budzik &b, time_t teraz) {
    if (!b.wl) return 0;
    for (int d = 0; d < 8; d++) {
      struct tm a;
      const time_t dzien = teraz + d * 86400;
      localtime_r(&dzien, &a);
      a.tm_hour = b.g;
      a.tm_min = b.m;
      a.tm_sec = 0;
      a.tm_isdst = -1;
      time_t t = pogoda::z_lokalnego(a);  // mktime() myli się tu o godzinę
      if (t <= teraz) continue;
      struct tm c;
      localtime_r(&t, &c);
      if (!b.dni || (b.dni >> ((c.tm_wday + 6) % 7) & 1)) return t;
    }
    return 0;
  }
  // n-ty z kolei (0 = najbliższy); 0 = nie ma
  time_t nastepny(int n, time_t teraz) const {
    time_t t[BUDZIKOW];
    int ile = 0;
    for (const auto &b : u.bud)
      if (time_t x = kiedy(b, teraz)) t[ile++] = x;
    std::sort(t, t + ile);
    return n < ile ? t[n] : 0;
  }
  bool dzwoni() const { return od_ != 0; }
  bool drzemie() const { return drzemka_ != 0; }
  int drzemka_min() const { return u.drzemka ? u.drzemka : 10; }
  void drzemka(time_t teraz) {
    od_ = 0;
    drzemka_ = teraz + drzemka_min() * 60;
  }
  void wylacz() { od_ = drzemka_ = 0; }
  // co sekundę; true = właśnie zaczął dzwonić
  bool budz(time_t teraz) {
    if (od_ && teraz - od_ > 600) od_ = 0;  // nikt nie reaguje 10 minut
    const time_t min = teraz / 60;
    if (drzemka_ && teraz >= drzemka_) {
      drzemka_ = 0;
      od_ = teraz;
      return true;
    }
    if (min == ost_min_) return false;
    const bool ciagle = ost_min_ && min - ost_min_ <= 2;  // nie po starcie ani po zmianie zegara
    const time_t od = ost_min_ * 60 + 59;
    ost_min_ = min;
    if (!ciagle) return false;
    for (auto &b : u.bud) {
      time_t t = kiedy(b, od);
      if (!t || t > teraz) continue;
      if (!b.dni) {  // jednorazowy
        b.wl = 0;
        zmien();
      }
      od_ = teraz;
      return true;
    }
    return false;
  }

 private:
  static const uint32_t MAGIC = 0x454B5231;  // "EKR1"
  void usun_siec_(const std::string &ssid) {
    int n = 0;
    for (int i = 0; i < SIECI; i++)
      if (sieci[i].ssid[0] && ssid != sieci[i].ssid) {
        if (n != i) sieci[n] = sieci[i];
        n++;
      }
    for (; n < SIECI; n++) memset(&sieci[n], 0, sizeof(SiecWifi));
  }
  bool zapisz_sieci_() {
    nvs_handle_t h;
    if (nvs_open("kolaj_wifi", NVS_READWRITE, &h) != ESP_OK) return false;
    bool ok = nvs_set_blob(h, "sieci", sieci, sizeof(sieci)) == ESP_OK && nvs_commit(h) == ESP_OK;
    nvs_close(h);
    return ok;
  }
  const char *domyslne_[pogoda::CZUJNIKI] = {};
  int zapis_za_ = 0;
  time_t od_ = 0, drzemka_ = 0, ost_min_ = 0;
};
inline Uklad uklad;

static const char *const MELODIE[MELODII] = {
    "a:d=8,o=6,b=140:c,e,g,c7,p,c,e,g,c7",
    "b:d=16,o=6,b=120:a,p,a,p,a,4p,a,p,a,p,a",
    "c:d=8,o=5,b=100:g,a,b,d6,4g6,p,d6,b,4g",
    "d:d=4,o=5,b=180:e6,d6,8c6,8d6,e6,c6,p,g"};

// ---------------------------------------------------------------------
//  Prognoza: za ile minut piec przestanie palić albo zacznie grzać.
//  Moduł zapamiętuje, przy jakiej temperaturze wody piec kończy i zaczyna palić (średnia
//  z ostatnich przełączeń), i liczy z tempa zmian. Bez 3 przełączeń każdego rodzaju: brak.
// ---------------------------------------------------------------------
class Prognoza {
 public:
  int minut = -1;  // -1 = nie wiadomo

  void init() {
    nvs_handle_t h;
    size_t rozm = sizeof(s_);
    if (pogoda::pamiec.otworz("kolaj_prog", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "s", &s_, &rozm) != ESP_OK || rozm != sizeof(s_) || s_.magic != MAGIC) s_ = {MAGIC, {0, 0}, {0, 0}};
    nvs_close(h);
  }
  // co sekundę w module pieca
  void tick(const Kociol &k) {
    if (k.aktywny && !std::isnan(k.woda)) woda_podania_ = k.woda;
    Tryb t = k.tryb();
    if (t != byl_) {
      // koniec palenia widać dopiero po przerwie, dlatego liczy się woda z ostatniego podania
      if (byl_ == T_PALI && t == T_PODTRZYMUJE) ucz_(0, woda_podania_);
      if (byl_ == T_PODTRZYMUJE && t == T_PALI) ucz_(1, k.woda);
      byl_ = t;
    }
    minut = -1;
    const int i = t == T_PALI ? 0 : t == T_PODTRZYMUJE ? 1 : -1;
    if (i < 0 || s_.ile[i] < 3 || std::isnan(k.woda) || std::isnan(k.woda_trend)) return;
    const float tempo = i ? -k.woda_trend : k.woda_trend, brak = i ? k.woda - s_.prog[i] : s_.prog[i] - k.woda;
    if (tempo < 0.5f || brak < 0) return;
    const float m = brak / tempo * 60;
    if (m <= 360) minut = std::max(5, (int) lroundf(m / 5) * 5);
  }

 private:
  static const uint32_t MAGIC = 0x50524F31;  // "PRO1"
  struct Stan {
    uint32_t magic;
    float prog[2];   // woda w chwili: [0] końca palenia, [1] początku palenia
    uint16_t ile[2];
  };
  void ucz_(int i, float w) {
    if (std::isnan(w)) return;
    s_.prog[i] = s_.ile[i] ? s_.prog[i] * 0.7f + w * 0.3f : w;
    if (s_.ile[i] < 1000) s_.ile[i]++;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_prog", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "s", &s_, sizeof(s_));
    nvs_commit(h);
    nvs_close(h);
  }
  Stan s_{MAGIC, {0, 0}, {0, 0}};
  Tryb byl_ = T_BRAK;
  float woda_podania_ = NAN;
};
inline Prognoza prognoza;

}  // namespace kolaj
