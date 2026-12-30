#pragma once
// =====================================================================
//  Oszczędzanie baterii i ekranu (v0.46)
//
//  Stopnie po czasie bez dotykania: 1 = ekran przygaszony, 2 = zgaszony (na baterii też oszczędne Wi-Fi),
//  3 = głęboki sen (tylko z baterii i tylko tam, gdzie program umie obudzić płytkę dotykiem).
//  Osobne czasy: praca z baterii 20 / 40 / 60 minut, bez baterii i na ładowarce 60 / 120 minut bez snu.
//  Tu jest sama logika, bez ekranu i Wi-Fi: test narzedzia/test_oszczedzanie.cpp. Wykonanie w kociol.yaml.
// =====================================================================
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace kolaj {

static const int OSZ_CZASOW = 14;
static const uint8_t OSZ_MIN[OSZ_CZASOW] = {0, 1, 2, 5, 10, 15, 20, 30, 40, 60, 90, 120, 180, 240};
static const char *const OSZ_TXT[OSZ_CZASOW] = {"nigdy", "1 min", "2 min", "5 min", "10 min", "15 min", "20 min",
                                                "30 min", "40 min", "1 godz.", "1,5 godz.", "2 godz.", "3 godz.", "4 godz."};
static const char *const OSZ_BAT_TXT[3] = {"wykryj", "jest", "nie ma"};
static const char *const OSZ_STAN_TXT[4] = {"pelny", "przygaszony", "zgaszony", "sen"};
enum OszBateria : uint8_t { OB_WYKRYJ, OB_JEST, OB_NIE_MA };

inline uint8_t osz_nr(int minut) {  // numer najbliższego czasu, nie krótszego niż podany
  for (int i = 0; i < OSZ_CZASOW; i++)
    if (OSZ_MIN[i] >= minut) return i;
  return OSZ_CZASOW - 1;
}

struct OszUst {
  uint32_t magic;
  uint8_t bateria;               // OszBateria
  uint8_t b_dim, b_off, b_sen;   // z baterii: numery w OSZ_MIN
  uint8_t s_dim, s_off;          // bez baterii i na ładowarce
  uint8_t jasnosc;               // przygaszony ekran, %
  uint8_t kontrola;              // co ile budzić się i sprawdzać ostrzeżenia, numer w OSZ_MIN (0 = nigdy)
  uint8_t wifi;                  // oszczędne Wi-Fi przy zgaszonym ekranie
  uint8_t czuwa;                 // v0.87: 0 = wg płytki, 1 = zamiast snu tylko czuwa, 2 = śpi
  uint8_t rez[2];
};

class Oszczedzanie {
 public:
  static const uint32_t MAGIC = 0x4F535A31;  // "OSZ1"
  static const uint32_t PO_ZDARZENIU = 300000, KONTROLA = 90000;
  OszUst u{};
  // Zasilanie baterii w 35r odcina prąd przy małym poborze (30.12: 20 mA, po ok. 32 s) i moduł sam już nie wstaje.
  // Czuwanie: ekran i jego sterownik uśpione, Wi-Fi rzadziej, ok. 99 mA; moduł zostaje w sieci i od razu reaguje na dotyk.
  #ifdef PLYTKA35R
  static const bool CZUWA = true;
  #else
  static const bool CZUWA = false;
  #endif
  bool czuwa() const { return u.czuwa ? u.czuwa == 1 : CZUWA; }
  bool umie_spac = false;  // płytka i funkcja modułu pozwalają na głęboki sen

  // bat = ustawienie baterii w nowym module, gasnie = dotychczasowe "Gasnie po" w minutach (60 = nie zmieniane)
  void domyslne(int bat, int gasnie) {
    u = {};
    u.magic = MAGIC;
    u.bateria = bat;
    u.b_dim = osz_nr(20), u.b_off = osz_nr(40), u.b_sen = osz_nr(60);
    u.s_dim = osz_nr(60), u.s_off = osz_nr(gasnie > 0 && gasnie < 60 ? gasnie : 120);
    u.jasnosc = 10;
    u.wifi = 1;
  }
  void popraw() {  // po wczytaniu: numery spoza listy
    for (uint8_t *p : {&u.b_dim, &u.b_off, &u.b_sen, &u.s_dim, &u.s_off, &u.kontrola}) *p = std::min<uint8_t>(*p, OSZ_CZASOW - 1);
    u.bateria = std::min<uint8_t>(u.bateria, OB_NIE_MA);
    if (u.czuwa > 2) u.czuwa = 0;
    u.jasnosc = std::max<uint8_t>(1, std::min<uint8_t>(u.jasnosc, 100));
  }
  // wykryta = miernik widzi ogniwo, z_niej = miernik widzi, że prąd płynie z baterii
  bool na_baterii(bool wykryta, bool z_niej) const {
    if (u.bateria == OB_NIE_MA) return false;
    if (wykryta) return z_niej;
    return u.bateria == OB_JEST;  // bez miernika nie wiadomo, czy jest ładowarka
  }
  int stan() const { return stan_; }
  bool kontrola() const { return kontrola_; }
  // ostrzeżenie, wiadomość, budzik, ekran zapalony z Home Assistanta: 5 minut pełnego ekranu
  void pokaz(uint32_t ms) {
    jasno_ = true;
    jasno_od_ = ms;
    kontrola_ = false;
    stan_ = 0;
  }
  // moduł obudził się sam: ekran ciemny przez 90 s, potem dalej spać
  void zacznij_kontrole(uint32_t ms) {
    kontrola_ = true;
    kontrola_od_ = ms;
    stan_ = 2;
  }
  // co sekundę. bezczynny = ms od dotknięcia, bat = praca z baterii, gasi = "Ekran gasnie sam",
  // slaba = bateria blisko progu (ekran po minucie), wolno_spac = nic nie trzyma modułu na nogach
  int tick(uint32_t ms, uint32_t bezczynny, bool bat, bool gasi, bool slaba, bool wolno_spac) {
    if (!start_) {
      start_ = true;
      od_ = ms;
      bat_ = nowa_ = bat;
    }
    // przejście ładowarka <-> bateria liczy czas od nowa; 10 s zgodnych odczytów, bo prąd się waha
    if (bat != nowa_) nowa_ = bat, zmiana_od_ = ms;
    if (bat_ != nowa_ && ms - zmiana_od_ >= 10000) {
      bat_ = nowa_;
      od_ = ms;
    }
    if (kontrola_) {
      if (ms - kontrola_od_ < KONTROLA) return stan_ = 2;
      if (bat_ && wolno_spac && umie_spac) return stan_ = 3;  // aż do zaśnięcia albo do pokaz()
      kontrola_ = false;
    }
    if (jasno_ && ms - jasno_od_ < PO_ZDARZENIU) return stan_ = 0;
    jasno_ = false;
    const uint32_t b = std::min(bezczynny, ms - od_);
    int off = OSZ_MIN[bat_ ? u.b_off : u.s_off];
    const int dim = gasi ? OSZ_MIN[bat_ ? u.b_dim : u.s_dim] : 0;
    if (!gasi) off = 0;
    if (slaba) off = 1;
    int s = 0;
    if (po_(b, dim)) s = 1;
    if (po_(b, off)) s = 2;
    if (gasi && bat_ && umie_spac && wolno_spac && po_(b, OSZ_MIN[u.b_sen])) s = 3;
    return stan_ = s;
  }
  bool bat() const { return bat_; }

 private:
  static bool po_(uint32_t b, int minut) { return minut > 0 && b >= (uint32_t) minut * 60000; }
  bool start_ = false, bat_ = false, nowa_ = false, jasno_ = false, kontrola_ = false;
  uint32_t od_ = 0, zmiana_od_ = 0, jasno_od_ = 0, kontrola_od_ = 0;
  int stan_ = 0;
};
inline Oszczedzanie oszczedzanie;

// Kiedy obudzić śpiący moduł przed budzikiem: zegar we śnie myli się do ok. 2 %, a po starcie trzeba jeszcze
// połączyć się z siecią i pobrać godzinę. 0 = nie ma budzika.
inline uint32_t osz_pobudka(uint32_t teraz, uint32_t budzik) {
  if (budzik <= teraz) return 0;
  const uint32_t za = budzik - teraz, zapas = 120 + za / 50;
  return za > zapas ? budzik - zapas : teraz + 1;
}
// Ile sekund spać do następnego zajrzenia. miernik = co 10 minut sprawdza, czy podłączono ładowarkę.
inline uint32_t osz_drzemka(uint32_t teraz, uint32_t pobudka, uint32_t kontrola, bool miernik) {
  uint32_t s = miernik ? 600 : 3600;
  for (uint32_t t : {pobudka, kontrola})
    if (t) s = std::min(s, t > teraz ? t - teraz : 1);
  return std::max<uint32_t>(s, 5);
}

}  // namespace kolaj
