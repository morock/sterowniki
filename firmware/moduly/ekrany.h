// =====================================================================
//  EspTool 2,8" - ekrany główne w jednym układzie, Menu i ekrany ustawień
//
//  Każdy ekran główny wygląda tak samo (szkice: EspTool\narzedzia-kociol28\projekt-*.png):
//    pasek:  nazwa, pod nią wersja i co widać, zegar, data, karta SD, dom, Wi-Fi,
//    lewa:   jedna duża liczba, linia stanu, 1-2 kafelki,
//    prawa:  do 5 kafelków ze szczegółami,
//    dół:    wykres albo opis i zębatka (Menu).
//  Treść przygotowują funkcje dane_...(Strona &), a rysuje ją wspólny kod. Rekuperacja ma
//  w środku duże przyciski biegów, więc rysowana jest osobno.
// =====================================================================
#pragma once
#include <algorithm>
#include <vector>
#include "jezyk.h"
#include <dirent.h>
#include "esp_wifi.h"
#include "esphome/components/wifi/wifi_component.h"
#include "kociol_ui.h"
#include "uklad.h"
#include "internet.h"
#include "wps.h"
#include "monitor_sieci.h"
#include "bateria.h"
#include "gry.h"
#include "webasto.h"
#include "zdalny.h"
#include "pilot.h"
#include "gps_ekran.h"
#include "can_sluch.h"
#include "rek_http.h"
#include "raport.h"
#include "kompozycje_dane.h"
#include "praca_czujnikow.h"

namespace kolaj {
inline bool tryb_dzieci();  // domownicy.h

static const char *const MIES_TXT[12] = {"stycznia", "lutego", "marca", "kwietnia", "maja", "czerwca",
                                         "lipca", "sierpnia", "wrzesnia", "pazdziernika", "listopada", "grudnia"};
static const char *const DZIEN_TXT[7] = {"niedziela", "poniedzialek", "wtorek", "sroda", "czwartek", "piatek", "sobota"};
static const char *const DZIEN2[7] = {"nd", "pn", "wt", "sr", "cz", "pt", "sb"};

struct Karta {
  std::string n, o, w;  // nazwa, dopisek, wartość (z nową linią = dwa małe wiersze)
  uint32_t kw = 0xFFFFFF, kn = 0x8FD3FF;
  int akcja = A_NIC;
};
enum Dol { D_TEKST, D_LINIA, D_DOBY, D_BATERIA };
struct Strona {
  std::string nazwa, tryb, duze, jedn, stan, tekst, dol_l, dol_p;
  uint32_t kd = 0xFFFFFF, ks = 0xC8D0D8, kt = 0xC8D0D8;
  int ad = A_NIC, adol = A_MODULY;  // co otwiera duża liczba i dół
  Karta l[2], p[5];
  int nl = 0, np = 0, dol = D_TEKST;
  int ncz = 0, cz[4] = {};  // v0.95: duże kafle czujników zamiast wspólnego układu (zegar_ekran.h)
  Karta &lewa() { return l[nl < 2 ? nl++ : 1]; }
  Karta &prawa() { return p[np < 5 ? np++ : 4]; }
};

// ---------------------------------------------------------------------
//  Drobne teksty
// ---------------------------------------------------------------------
inline int szer_tekstu(const lv_font_t *f, const std::string &t) {
  int x = 0;
  for (size_t i = 0; i < t.size(); i++) {
    const uint8_t c = t[i];
    if (c >= 0x80 && c < 0xC0) continue;
    uint32_t z = c;
    if (c >= 0xC0 && i + 1 < t.size()) z = (c & 0x1F) << 6 | (t[i + 1] & 0x3F);
    x += lv_font_get_glyph_width(f, z, 0);
  }
  return x;
}
inline std::string trwa(uint32_t sek) {  // "48 min", "1 h 53 min", "3 dni"
  unsigned m = sek / 60;
  return m < 60 ? esphome::str_sprintf("%u min", m) : m < 2880 ? esphome::str_sprintf("%u h %02u min", m / 60, m % 60)
                                                                : esphome::str_sprintf("%u dni", m / 1440);
}
inline std::string godz_txt(time_t t) {
  struct tm a;
  localtime_r(&t, &a);
  return esphome::str_sprintf("%02d:%02d", a.tm_hour, a.tm_min);
}
inline std::string bud_txt(time_t t) {  // "pt 06:30"
  struct tm a;
  localtime_r(&t, &a);
  return std::string(TL(DZIEN2[a.tm_wday])) + " " + godz_txt(t);
}
static const char *const FUNKCJA_TXT[M_ROL] = {"Kociol", "brak", "Akwarium", "Rekuperacja"};
// nazwa nadana przez użytkownika; starsze wersje jej nie wysyłają, wtedy funkcja albo nazwa sieciowa
inline std::string nazwa_modulu(const Modul &m) {
  if (m.wysw[0]) return m.wysw;
  if (m.rola != M_ODBIOR && m.rola < M_ROL) return TL(FUNKCJA_TXT[m.rola]);
  std::string t = m.nazwa;
  if (!t.empty()) t[0] = toupper(t[0]);
  return t;
}
inline int widok_roli(uint8_t r) {
  return r == M_KOCIOL ? V_KOCIOL : r == M_AKWARIUM ? V_AKWARIUM : r == M_REKUPERACJA ? V_REKUPERACJA : V_CZUJNIKI;
}
// v0.87: licznik i samochód jako funkcja modułu. W sieci to nadal moduł bez funkcji (rola Odbior), starsze wersje nie znałyby nowej roli.
inline int funkcja() {
  #ifdef Z_LICZNIK
  if (sync_modul.rola == M_ODBIOR && uklad.u.fun <= F_SAMOCHOD) return uklad.u.fun;
  #endif
  return F_ROLA;
}
inline const char *funkcja_txt() { return funkcja() == F_LICZNIK ? "Licznik" : funkcja() == F_SAMOCHOD ? "Samochod" : FUNKCJA_TXT[sync_modul.rola]; }
// co ma pokazywać ekran główny wg ustawień
inline int widok_glowny() {
  if (uklad.u.glowny == G_ZEGAR) return V_ZEGAR;
  if (uklad.u.glowny == G_ODCZYT) {
    #ifdef PILOT_RADIA
    if (uklad.u.zrodlo[0] == '@') return V_RADIO;
    #endif
    // moduł bez funkcji albo z taką samą funkcją jak ten: pokazujemy jego czujniki
    const Modul *m = sync_modul.wybrany_modul();
    const uint8_t r = m ? m->rola : uklad.u.odczyt;
    return r == M_ODBIOR || (r == sync_modul.rola && uklad.u.zrodlo[0]) ? V_ZDALNE : widok_roli(r);
  }
  return funkcja() == F_LICZNIK ? V_LICZNIK : funkcja() == F_SAMOCHOD ? V_SAMOCHOD : widok_roli(sync_modul.rola);
}

// --- własne czujniki ---
// co ten moduł pokazuje - krótko, na listę w innych modułach
inline std::string co_pokazuje() {
  if (uklad.u.glowny == G_ZEGAR) return TL("zegar");
  if (uklad.u.glowny == G_WLASNY) return funkcja() == F_LICZNIK ? TL("licznik") : funkcja() == F_SAMOCHOD ? TL("samochod") : sync_modul.rola == M_ODBIOR ? TL("czujniki") : TL("wlasny");
  if (uklad.u.zrodlo[0] == '@') return "Radio";
  const Modul *m = sync_modul.wybrany_modul();
  if (!m) m = sync_modul.znajdz(uklad.u.odczyt);
  return m ? nazwa_modulu(*m) : std::string(TL(FUNKCJA_TXT[uklad.u.odczyt % M_ROL]));
}
// pusty kafelek: miejsce na czujnik, stuknięcie otwiera rozpiskę podłączeń
inline void karta_pusta(Karta &k, const std::string &n, const char *co) {
  k = {n, co, "--", 0x8A949E};
  k.akcja = A_PODLACZ;
}
inline bool cz_jest(int i) { return i >= 0 && i < pogoda::CZUJNIKI && !std::isnan(kui.wt[i]); }
inline int cz_glowny() {
  if (cz_jest(uklad.u.czujnik)) return uklad.u.czujnik;
  for (int i = 0; i < pogoda::CZUJNIKI; i++)
    if (cz_jest(i)) return i;
  return -1;
}
inline pogoda::Wynik cz_dzis(int i) { return koc.czas_ok ? pogoda::historia.dzis(i, koc.teraz) : pogoda::Wynik{}; }
inline pogoda::Wynik cz_doba(int i) { return koc.czas_ok ? pogoda::historia.doba(i, koc.teraz) : pogoda::Wynik{}; }
inline std::string cz_zakres(int i) {  // "17.6 - 19.9"
  auto w = cz_dzis(i);
  return w.t_ok ? esphome::str_sprintf("%.1f - %.1f", w.tmin, w.tmax) : std::string("");
}
inline void karta_czujnika(Karta &k, int i) {
  k = {pogoda::NAZWY[i], cz_zakres(i), stopnie(kui.wt[i])};
  if (!std::isnan(kui.wh[i])) k.o = esphome::str_sprintf("wilg. %.0f%%", kui.wh[i]);
  k.akcja = A_SZCZ0 + i;
}

#ifdef Z_BME
inline std::string cis_zmiana(bool ile = true) {  // przez ostatnie 3 godziny
  const float z = bme.zmiana3h();
  return std::isnan(z) ? std::string("") : std::string(TL(z >= 1 ? "rosnie" : z <= -1 ? "spada" : "bez zmian")) + (ile && fabsf(z) >= 1 ? esphome::str_sprintf(" %+.1f", z) : std::string(""));
}
inline void karta_cisnienia(Karta &k) {
  k = {TL("Cisnienie"), cis_zmiana(), esphome::str_sprintf("%.0f hPa", bme.o.hpa)};
  k.akcja = A_CISWYK;
}
#endif

// --- inne moduły ---
// krótki opis do paska: po jednym module z własną pracą w wierszu
inline std::string inne_tekst(int wierszy, uint8_t bez, uint32_t &kolor) {
  std::string t;
  for (const auto &m : sync_modul.moduly) {
    if (!wierszy || !sync_modul.obecny(m) || m.rola == M_ODBIOR || m.rola >= M_ROL || m.rola == bez) continue;
    std::string x = m.opis;
    for (auto &z : {std::pair<const char *, const char *>{"podtrzymuje", TL("podtrz.")}, {", wegiel ", ", "}, {", coal ", ", "}})
      if (size_t i = x.find(z.first); i != std::string::npos) x.replace(i, strlen(z.first), z.second);
    static const char *const N[M_ROL] = {"Piec: ", "", "Akwarium: ", "Rekuperacja: "};
    int takich = sync_modul.rola == m.rola;  // dwa moduły z tą samą funkcją: nazwa zamiast funkcji
    for (const auto &y : sync_modul.moduly) takich += sync_modul.obecny(y) && y.rola == m.rola;
    t += (t.empty() ? "" : "\n") + (takich > 1 ? nazwa_modulu(m) + ": " : std::string(TL(N[m.rola]))) + x;
    if (m.alarm) kolor = 0xFF5050;
    wierszy--;
  }
  return t;
}
// kafelek modułu: nazwa, pierwsze słowa opisu i temperatura z opisu
inline void karta_modulu(Karta &k, int i) {
  const Modul &m = sync_modul.moduly[i];
  const std::string t = m.opis;
  size_t st = t.find("°"), pocz = st == std::string::npos ? st : t.rfind(' ', st);
  k = {};
  k.n = nazwa_modulu(m);
  k.o = t.substr(0, t.find(','));
  if (st != std::string::npos) k.w = t.substr(pocz == std::string::npos ? 0 : pocz + 1, st + 2 - (pocz == std::string::npos ? 0 : pocz + 1));
  if (k.o.find("°") != std::string::npos) k.o = k.o.substr(0, k.o.find(' '));
  k.kw = m.alarm ? 0xFF5050 : 0xFFFFFF;
  k.akcja = A_MODUL0 + i + 1;
}
// pogoda z internetu: 0 = teraz, 1 = dziś, 2 = jutro, 3 = pojutrze
inline void karta_pogody(Karta &k, int i) {
  const PogodaNet &p = internet.p;
  k = {};
  k.akcja = A_PROGNOZA;
  if (i == 0) {
    k.n = TL("Na dworze");
    k.o = pogoda_opis(p.kod);
    k.w = stopnie(p.teraz);
    return;
  }
  struct tm a;
  const time_t t = koc.teraz + (i - 1) * 86400;
  localtime_r(&t, &a);
  k.n = i == 1 ? std::string(TL("Dzis")) : i == 2 ? std::string(TL("Jutro")) : std::string(TL(DZIEN_TXT[a.tm_wday]));
  if (!k.n.empty()) k.n[0] = toupper(k.n[0]);
  k.o = pogoda_opis(p.kod_dnia[i - 1]);
  if (p.opad[i - 1] >= 20) k.o += esphome::str_sprintf(" %d%%", p.opad[i - 1]);
  if (!std::isnan(p.min[i - 1])) k.w = esphome::str_sprintf("%.0f / %.0f°", p.min[i - 1], p.max[i - 1]);
}
// kłopot w innym module niż ten, który widać
inline bool obcy_alarm(Strona &s) {
  for (const auto &m : sync_modul.moduly)
    if (sync_modul.obecny(m) && m.alarm && m.rola != rola_widoku()) {
      s.stan = nazwa_modulu(m) + ": " + m.opis;
      s.ks = 0xFF5050;
      return true;
    }
  for (const auto &m : sync_modul.moduly)
    if (sync_modul.zamilkl(m) && m.rola != rola_widoku()) {
      s.stan = nazwa_modulu(m) + ": " + m.straz.opis();
      s.ks = 0xFF5050;
      return true;
    }
  return false;
}
// nazwa na pasku: własna albo modułu, którego dane widać
inline void podpisz(Strona &s, uint8_t rola, const char *domyslna) {
  if (sync_modul.rola == rola) {
    s.nazwa = uklad.u.nazwa;
    s.tryb = TL("wlasny");
    return;
  }
  const Modul *m = sync_modul.znajdz(rola);
  s.nazwa = m ? nazwa_modulu(*m) : std::string(domyslna);
  s.tryb = TL("odczyt");
}

// ---------------------------------------------------------------------
//  Kocioł: ile węgla i do kiedy, czy pali, ile spala
// ---------------------------------------------------------------------
// ile spalono wczoraj od początku doby pieca do tej samej godziny; NAN = brak pełnych danych
inline float wczoraj_do_teraz(const Kociol &k) {
  if (!k.czas_ok || k.dzis() <= 0) return NAN;
  struct tm a;
  localtime_r(&k.teraz, &a);
  const int32_t pocz = (k.dzis() - 1) * 24 + k.ust.dzien_od;
  const int godz = godzina_lokalna(k.teraz) - (k.dzis() * 24 + k.ust.dzien_od);
  if (godz < 0 || godz > 23) return NAN;
  float x = 0;
  for (int i = 0; i <= godz; i++) {
    if (!k.jest_godzina(pocz + i)) return NAN;
    x += k.kg_godziny(pocz + i) * (i < godz ? 1.0f : a.tm_min / 60.0f);
  }
  return x;
}
inline std::string koc_duze(float kg) { return std::isnan(kg) ? "--" : esphome::str_sprintf(kg >= 100 ? "%.0f" : "%.1f", kg); }

inline void dane_kociol(Strona &s) {
  const Kociol &k = koc;
  const Odczyty &o = kui.o;
  podpisz(s, M_KOCIOL, TL("Kociol"));
  s.dol = D_DOBY;
  s.adol = A_SPALANIE;
  s.ad = A_ZASYP;
  const bool gotowe = !sync_modul.podglad || (sync_modul.polaczony() && sync_modul.komplet());
  const uint32_t kz = kolor_zasobnika(0);
  s.duze = gotowe ? koc_duze(k.s->zasobnik_kg) : "--";
  s.jedn = "kg";
  s.kd = kz == 0x60C060 || !gotowe ? 0xFFFFFF : kz;
  // linia stanu: najpierw kłopoty, potem do kiedy wystarczy węgla
  const float dni = k.dni_do_konca();
  const bool wej = wejscia.stan(R_PODAJNIK) >= 0;
  s.ks = 0xFF5050;
  if (!gotowe) {
    s.stan = sync_modul.opis();
    s.stan = s.stan.substr(0, s.stan.find('\n'));
    s.ks = 0xFFD166;
  } else if (wejscia.potrzebny() && !wejscia.adres) {
    s.stan = TL("EKSPANDER NIE ODPOWIADA");
  } else if (wejscia.stan(R_ZASILANIE) >= 0 && !wejscia.praca[R_ZASILANIE]) {
    s.stan = TL("BRAK ZASILANIA PIECA");
  } else if (obcy_alarm(s)) {
  } else if (std::isnan(dni)) {
    s.stan = TL("za malo danych na prognoze");
    s.ks = 0xC8D0D8;
  } else if (k.malo_wegla()) {
    s.stan = dni < 2 ? esphome::str_sprintf("DOSYP: zostalo %.0f h", dni * 24) : esphome::str_sprintf("DOSYP: zostalo %.0f dni", dni);
  } else {
    time_t t = k.nastepny_zaladunek();
    struct tm a;
    localtime_r(&t, &a);
    s.stan = TL("wystarczy do ") + (dni < 6 ? std::string(TL(DZIEN2[a.tm_wday])) + esphome::str_sprintf(" %02d:00", a.tm_hour)
                                        : esphome::str_sprintf("%d ", a.tm_mday) + TL(MIES_TXT[a.tm_mon]));
    s.ks = s.kd;
  }

  // czy grzeje, od kiedy i za ile się zmieni
  Karta &t = s.lewa();
  static const char *const TR[4] = {"--", "PALI", "PODTRZYMUJE", "STOI"};
  static const uint32_t TK[4] = {0x8A949E, 0xFF9F80, 0x9BE38F, 0xFF5050};
  const Tryb tr = k.tryb();
  t.n = !gotowe ? "--" : !wej ? TL("BRAK WEJSCIA") : k.kalibracja ? TL("KALIBRACJA") : k.zgasl ? TL("CHYBA ZGASL") : TR[tr];
  t.kn = !gotowe ? 0x8A949E : !wej || k.zgasl || k.nie_rusza ? 0xFF5050 : k.kalibracja ? 0x8FD3FF : TK[tr];
  if (k.czas_ok && k.d->tryb_od && (uint32_t) k.teraz >= k.d->tryb_od) t.o = TL("od ") + trwa((uint32_t) k.teraz - k.d->tryb_od);
  int prog = prognoza.minut;
  if (sync_modul.podglad) {
    const Modul *m = sync_modul.znajdz(M_KOCIOL);
    prog = m ? m->prognoza : -1;
  }
  if (prog >= 0 && !k.zgasl && (tr == T_PALI || tr == T_PODTRZYMUJE))
    t.w = std::string(tr == T_PALI ? TL("koniec za") : TL("pali za"))  /* krótko: obok stoi PODTRZYMUJE */ + (prog < 60 ? esphome::str_sprintf("\nok. %d min", prog)
                                                                              : esphome::str_sprintf("\nok. %d h %02d", prog / 60, prog % 60));
  else if (k.s->ost_start)
    t.w = k.aktywny ? TL("teraz\npodaje") : TL("podano\n") + godz_txt(k.s->ost_start);
  t.kw = 0xC8D0D8;
  t.akcja = A_SPALANIE;
  Karta &w = s.lewa();
  w = {TL("Woda"), TL("powrot ") + stopnie(o.powrot), stopnie(o.woda)};
  if (!std::isnan(o.spaliny)) {
    const std::string sp = TL("spaliny ") + esphome::str_sprintf("%.0f°", o.spaliny);
    w.o = std::isnan(o.powrot) ? sp : esphome::str_sprintf("%.0f° ", o.powrot) + sp;
  }
  w.akcja = A_WODA;
  if (!sync_modul.podglad && std::isnan(o.woda)) karta_pusta(w, TL("Woda"), TL("podlacz czujnik"));
  if (!sync_modul.podglad && !wej) t.akcja = A_PODLACZ, t.w = TL("stuknij:\npodlaczenia");

  // spalanie: dziś z porównaniem, dwa poprzednie pełne dni
  Karta &d = s.prawa();
  d = {TL("Dzis"), "", gotowe ? esphome::str_sprintf("%.1f kg", k.dzis_kg()) : std::string("--")};
  d.akcja = A_SPALANIE;
  const float wcz = wczoraj_do_teraz(k);
  if (!std::isnan(wcz) && wcz >= 0.3f) {
    const int p = (int) lroundf((k.dzis_kg() / wcz - 1) * 100);
    d.o = p == 0 ? std::string(TL("jak wczoraj")) : esphome::str_sprintf(p < 0 ? "%d%% mniej" : "%d%% wiecej", abs(p));
  } else if (!std::isnan(k.zl(1))) {
    d.o = esphome::str_sprintf("%.2f zl", k.zl(k.dzis_kg()));
  }
  for (int i = 1; i <= 2; i++) {
    Karta &x = s.prawa();
    const int32_t nr = k.dzis() - i;
    x.n = !gotowe ? "--" : i == 1 ? std::string(TL("Wczoraj, ")) + dzien_tyg(nr) : std::string(TL(DZIEN_TXT[(nr + 4) % 7]));
    if (i == 2 && !x.n.empty()) x.n[0] = toupper(x.n[0]);
    x.akcja = A_SPALANIE;
    if (!gotowe || !k.jest_dzien(nr)) {
      x.w = "--";
      x.o = gotowe ? TL("brak danych") : "";
      continue;
    }
    const float kg = k.kg_dnia(nr), noc = k.noc_dnia(nr);
    x.w = esphome::str_sprintf("%.1f kg", kg);
    x.o = esphome::str_sprintf("dz %.1f noc %.1f", std::max(0.0f, kg - noc), noc);
  }
  // czwarty kafelek: popielnik, gdy prawie pełny, inaczej pompa, a bez pompy nawiew
  Karta &c = s.prawa();
  const float pop = k.popiol_kg();
  if (gotowe && k.ust.popiel_poj > 0 && pop >= 0.9f * k.ust.popiel_poj) {
    c = {TL("Popielnik"), TL("oproznij"), koc_kg(pop), pop >= k.ust.popiel_poj ? 0xFF5050u : 0xFFD166u};
    c.akcja = A_POPIOL;
  } else if (wejscia.wejscie[R_POMPA] != WEJ_BRAK) {
    c = {TL("Pompa CO"), TL("dzis ") + esphome::str_sprintf("%u h %02u", (unsigned) (pompa.s.sek_dzis / 3600), (unsigned) (pompa.s.sek_dzis / 60 % 60)),
         pompa.aktywny ? TL("pracuje") : TL("stoi"), pompa.aktywny ? 0x9BE38Fu : 0xFFFFFFu};
    c.akcja = A_WODA;
  } else {
    c = {kui.nazwa_dht, std::isnan(o.wilg) ? std::string("") : esphome::str_sprintf("wilg. %.0f%%", o.wilg), stopnie(o.dht)};
    c.akcja = A_DHT;
    if (!sync_modul.podglad && std::isnan(o.dht)) karta_pusta(c, kui.nazwa_dht, TL("podlacz DHT22"));
    #ifdef Z_BME
    else if (bme.jest()) c.o = esphome::str_sprintf("%.0f hPa", bme.o.hpa);
    #endif
  }
  #ifdef Z_BME
  if (c.akcja == A_WODA && bme.jest()) s.tryb = esphome::str_sprintf("%.0f hPa", bme.o.hpa);  // miejsce ma pompa: ciśnienie do nagłówka
  #endif
}

// trzy ostatnie doby pieca (od 5:00), słupek = godzina; wszystkie w jednej skali
inline void doby_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const Kociol &k = koc;
  if (k.dzis() <= 2 || k.g->ost <= 0) return;
  const int32_t pocz = (k.dzis() - 2) * 24 + k.ust.dzien_od;
  float mx = 0.05f;
  for (int i = 0; i < 72; i++) mx = std::max(mx, k.kg_godziny(pocz + i));
  // szerokość doby i miejsce na napis z wielkości kafelka i czcionki (na 2,8": 83 i 19), żeby na dużych ekranach wypełnić kafelek
  const int doba = (lv_area_get_width(&a) - 5) / 3, gora = 4 + lv_font_get_line_height(&lv_font_montserrat_12);
  for (int n = 0; n < 3; n++) {
    const int x0 = a.x1 + 4 + n * doba, y1 = a.y2 - 4;
    wyk_prost(l, x0, a.y1 + 3, x0 + doba - 4, a.y2 - 3, 0x0E1217);
    const int32_t d = k.dzis() - 2 + n;
    std::string t = n == 2 ? TL("dzis") : std::string(dzien_tyg(d)) + " " + data_dnia(d);
    wyk_napis(l, x0 + 4, a.y1 + 3, doba - 9, LV_TEXT_ALIGN_LEFT, t.c_str(), n == 2 ? 0xFFD166 : 0xC8D0D8);
    for (int g = 0; g < 24; g++) {
      const int32_t nr = pocz + n * 24 + g;
      const int x = x0 + 4 + g * (doba - 11) / 24, xb = x0 + 4 + (g + 1) * (doba - 11) / 24 - 2;
      wyk_prost(l, x, y1, xb, y1, 0x56606B);
      if (!k.jest_godzina(nr)) continue;
      const int h = (int) lroundf(k.kg_godziny(nr) / mx * (y1 - a.y1 - gora));
      if (h > 0) wyk_prost(l, x, y1 - h, xb, y1 - 1, k.noc(nr % 24) ? 0x4FA3FF : 0xFF7A59);
    }
  }
}

// ---------------------------------------------------------------------
//  Akwarium
// ---------------------------------------------------------------------
inline void dane_akwarium(Strona &s) {
  const AkwDane &d = akw.d;
  const bool ok = sync_modul.swieze(M_AKWARIUM), wlasne = sync_modul.rola == M_AKWARIUM;
  podpisz(s, M_AKWARIUM, TL("Akwarium"));
  s.dol = D_LINIA;
  s.adol = A_AKW_WYKRES;
  int g = -1;
  for (int i = 3; i >= 0; i--)
    if (d.c[i].jest && (g < 0 || d.c[i].pilnowany || !d.c[g].pilnowany)) g = i;
  s.duze = ok && g >= 0 ? stopnie(d.c[g].t) : std::string("--");
  s.ad = A_AKW_WYKRES;
  if (!ok) {
    s.stan = sync_modul.znajdz(M_AKWARIUM) ? TL("lacze z modulem...") : TL("szukam modulu w sieci...");
    s.ks = 0xFFD166;
  } else if (g < 0) {
    s.stan = wlasne ? TL("podlacz czujnik wody") : TL("brak czujnikow");
    s.ks = 0xFFD166;
  } else if (akw.alarm()) {
    s.stan = akw.skrot();
    s.ks = s.kd = 0xFF5050;
  } else if (obcy_alarm(s)) {
  } else if (g >= 0 && d.c[g].pilnowany) {
    s.stan = esphome::str_sprintf("w normie %.0f - %.0f°", d.prog_min, d.prog_max);
    s.ks = 0x9BE38F;
  } else {
    s.stan = TL("wybierz czujnik wody");
    s.ks = 0xFFD166;
  }
  if (ok && g >= 0 && !std::isnan(d.c[g].tmin)) {
    s.lewa() = {TL("Max dzis"), "", stopnie(d.c[g].tmax)};
    s.lewa() = {TL("Min dzis"), "", stopnie(d.c[g].tmin)};
  } else {
    s.lewa() = {TL("Max dzis"), "", "--", 0x8A949E};
    s.lewa() = {TL("Min dzis"), "", "--", 0x8A949E};
  }
  for (int i = 0; ok && i < 4; i++) {
    if (i == g || !d.c[i].jest) continue;
    Karta &k = s.prawa();
    k = {d.c[i].nazwa, std::isnan(d.c[i].tmin) ? std::string("") : esphome::str_sprintf("%.1f - %.1f", d.c[i].tmin, d.c[i].tmax),
         stopnie(d.c[i].t), d.c[i].alarm ? 0xFF5050u : 0xFFFFFFu};
    k.akcja = A_AKW0 + i;
  }
  if (ok && !std::isnan(d.pow_t))
    s.prawa() = {TL("Powietrze"), std::isnan(d.pow_h) ? std::string("") : esphome::str_sprintf("wilg. %.0f%%", d.pow_h), stopnie(d.pow_t)};
  if (wlasne && s.np && !std::isnan(d.pow_t)) s.p[s.np - 1].akcja = A_SZCZ0 + (cz_jest(0) ? 0 : 1);  // wykres własnego DHT
  #ifdef Z_BME
  const bool cis = wlasne && bme.jest() && s.np < 4;
  #endif
  // wolne miejsca na czujniki widać od razu, także w module bez żadnego czujnika
  if (wlasne) {
    const int wolne = g < 0 ? 2 : 3 - s.np;
    for (int i = 0; i < wolne && s.np < 3; i++)
      karta_pusta(s.prawa(), g < 0 && i == 0 ? std::string(TL("Woda")) : TL("Czujnik ") + std::to_string(i + 2), TL("podlacz DS18B20"));
    if (std::isnan(d.pow_t) && s.np < 4) karta_pusta(s.prawa(), TL("Powietrze"), TL("podlacz DHT22"));
    if (g < 0) {
      s.ad = s.adol = A_PODLACZ;
      s.dol = D_TEKST;
      s.tekst = TL("Wode mierzy DS18B20 (wodoodporny)\nna IO22 albo IO27. Stuknij kafelek,\naby zobaczyc podlaczenia.");
    }
  }
  #ifdef Z_BME
  if (cis) karta_cisnienia(s.prawa());
  #endif
}

// ---------------------------------------------------------------------
//  Własne czujniki (moduł bez funkcji, np. Webasto)
// ---------------------------------------------------------------------
inline void dane_czujniki(Strona &s) {
  s.nazwa = uklad.u.nazwa;
  s.tryb = TL("czujniki");
  s.dol = D_LINIA;
  const int g = cz_glowny();
  if (g < 0) {
    s.duze = "--";
    s.stan = TL("podlacz czujnik");
    s.ks = 0xFFD166;
    s.ad = A_PODLACZ;
    s.lewa() = {TL("Max dzis"), "", "--", 0x8A949E};
    s.lewa() = {TL("Min dzis"), "", "--", 0x8A949E};
    karta_pusta(s.prawa(), pogoda::io1_txt, TL("DHT22 albo DS18B20"));
    karta_pusta(s.prawa(), "IO27", TL("DHT22 albo DS18B20"));
    s.p[0].w = s.p[1].w = "";
    s.dol = D_TEKST;
    s.tekst = inne_tekst(3, M_ROL, s.kt);
    return;
  }
  s.ad = s.adol = A_SZCZ0 + g;
  s.duze = stopnie(kui.wt[g]);
  s.stan = pogoda::NAZWY[g];
  s.ks = 0x8FD3FF;
  if (!std::isnan(kui.wh[g])) s.stan += esphome::str_sprintf(", wilg. %.0f%%", kui.wh[g]);
  obcy_alarm(s);
  auto w = cz_dzis(g);
  if (w.t_ok) {
    s.lewa() = {TL("Max dzis"), "", stopnie(w.tmax)};
    s.lewa() = {TL("Min dzis"), "", stopnie(w.tmin)};
  }
  for (int i = 0; i < pogoda::CZUJNIKI && s.np < 5; i++)
    if (i != g && cz_jest(i)) karta_czujnika(s.prawa(), i);
  #ifdef Z_BME
  if (bme.jest() && s.np < 5) karta_cisnienia(s.prawa());
  #endif
  if (s.np < 3 && !std::isnan(kui.wh[g])) {
    s.prawa() = {TL("Wilgotnosc"), w.h_ok ? esphome::str_sprintf("%.0f - %.0f%%", w.hmin, w.hmax) : std::string(""), esphome::str_sprintf("%.0f%%", kui.wh[g])};
    s.prawa() = {TL("Punkt rosy"), "", stopnie(pogoda::punkt_rosy(kui.wt[g], kui.wh[g]))};
  }
  for (int p = 0; p < 2 && s.np < 2; p++)  // wolne złącza
    if (pogoda::czujniki.tryb(p) == pogoda::PIN_SZUKAM && !pogoda::czujniki.zajety(p)) karta_pusta(s.prawa(), p ? "IO27" : pogoda::io1_txt, TL("wolne zlacze")), s.p[s.np - 1].w = "";
}

// ---------------------------------------------------------------------
//  Czujniki innego modułu (np. Webasto), układ jak przy własnych
// ---------------------------------------------------------------------
inline void dane_zdalne(Strona &s) {
  const Modul *m = sync_modul.wybrany_modul();
  const SyncCzujniki &d = sync_modul.obce;
  const uint32_t temu = esphome::millis() - sync_modul.ost_obce;
  const bool ok = sync_modul.ost_obce != 0;  // także stare dane: moduł mógł zniknąć z sieci (np. odjechał)
  s.nazwa = m ? nazwa_modulu(*m) : std::string(uklad.u.zrodlo);
  s.tryb = TL("odczyt");
  s.dol = D_LINIA;
  s.adol = s.ad = A_MODULY;
  auto st = [](int16_t v) { return v == SYNC_BRAK ? std::string("--") : esphome::str_sprintf("%.1f°", v / 10.0f); };
  if (!ok || d.glowny < 0) {
    s.duze = "--";
    s.stan = !m ? TL("szukam modulu w sieci...") : ok ? TL("modul nie ma czujnikow") : TL("czekam na dane...");
    s.ks = 0xFFD166;
    s.lewa() = {TL("Max dzis"), "", "--", 0x8A949E};
    s.lewa() = {TL("Min dzis"), "", "--", 0x8A949E};
    s.prawa() = {TL("Czujniki"), m ? m->opis : TL("modul poza siecia"), ""};
    s.p[0].akcja = A_MODULY;
    s.dol = D_TEKST;
    s.tekst = m && !ok ? TL("Jesli dane nie przyjda, modul ma starsza\nwersje programu (potrzebna v0.20).") : "";
    return;
  }
  const SyncCzujnik &g = d.c[d.glowny];
  s.duze = st(g.t);
  s.stan = g.n;
  s.ks = 0x8FD3FF;
  if (g.h != SYNC_BRAK) s.stan += esphome::str_sprintf(", wilg. %.0f%%", g.h / 10.0f);
  if (temu > 20000) {
    s.stan = TL("brak od ") + trwa(temu / 1000);
    s.ks = 0xFFD166;
    s.kd = 0x8A949E;
  } else {
    obcy_alarm(s);
  }
  s.lewa() = {TL("Max dzis"), "", st(g.tmax)};
  s.lewa() = {TL("Min dzis"), "", st(g.tmin)};
  for (int i = 0; i < pogoda::CZUJNIKI && s.np < 5; i++) {
    const SyncCzujnik &c = d.c[i];
    if (i == d.glowny || c.t == SYNC_BRAK) continue;
    s.prawa() = {c.n, c.h != SYNC_BRAK ? esphome::str_sprintf("wilg. %.0f%%", c.h / 10.0f)
                      : c.tmin != SYNC_BRAK ? esphome::str_sprintf("%.1f - %.1f", c.tmin / 10.0f, c.tmax / 10.0f) : std::string(""), st(c.t)};
  }
  if (!s.np && g.h != SYNC_BRAK) {
    s.prawa() = {TL("Wilgotnosc"), "", esphome::str_sprintf("%.0f%%", g.h / 10.0f)};
    s.prawa() = {TL("Punkt rosy"), "", stopnie(pogoda::punkt_rosy(g.t / 10.0f, g.h / 10.0f))};
  }
  #ifdef Z_BME
  if (bme.jest() && s.np < 4) karta_cisnienia(s.prawa());
  #endif
}
// odpowiedź dla modułu, który pokazuje nasze czujniki
inline void wlasne_czujniki(SyncCzujniki &x) {
  auto k = [](float v) { return std::isnan(v) ? SYNC_BRAK : (int16_t) lroundf(v * 10); };
  x.glowny = cz_glowny();
  for (int i = 0; i < pogoda::CZUJNIKI; i++) {
    auto &c = x.c[i];
    Uklad::ustaw(c.n, sizeof(c.n), pogoda::NAZWY[i]);
    c.t = k(kui.wt[i]);
    c.h = k(kui.wh[i]);
    auto d = cz_jest(i) ? cz_dzis(i) : pogoda::Wynik{};
    c.tmin = d.t_ok ? k(d.tmin) : SYNC_BRAK;
    c.tmax = d.t_ok ? k(d.tmax) : SYNC_BRAK;
  }
  for (auto &h : x.hist) h = SYNC_BRAK;
  if (x.glowny < 0 || !koc.czas_ok) return;
  x.ost = godzina_lokalna(koc.teraz);
  const uint32_t ge = koc.teraz / 3600;
  for (int i = 0; i < 24; i++) {
    auto w = pogoda::historia.zapytaj(x.glowny, ge - 23 + i, ge - 22 + i);
    if (w.t_ok) x.hist[i] = k(w.tavg);
  }
}

// ---------------------------------------------------------------------
//  Bateria (INA219 / INA3221)
// ---------------------------------------------------------------------
// płynnie: czerwony do 10%, pomarańczowy 20%, żółty 30%, zielony od 40%
inline uint32_t bateria_kolor_proc(float p) {
  static const struct { float p; uint32_t k; } K[4] = {{10, 0xFF5050}, {20, 0xFF9F40}, {30, 0xFFD166}, {40, 0x60C060}};
  if (std::isnan(p)) return 0x8A949E;
  if (p <= K[0].p) return K[0].k;
  for (int i = 1; i < 4; i++)
    if (p < K[i].p) {
      const float f = (p - K[i - 1].p) / (K[i].p - K[i - 1].p);
      uint32_t w = 0;
      for (int b = 16; b >= 0; b -= 8) {
        const float x = K[i - 1].k >> b & 0xFF, y = K[i].k >> b & 0xFF;
        w |= (uint32_t) lroundf(x + (y - x) * f) << b;
      }
      return w;
    }
  return K[3].k;
}
inline uint32_t bateria_kolor() { return bateria_kolor_proc(bateria.jest() ? bateria.proc : NAN); }
// "42 min", "1 h 50 min", od 5 godzin same godziny
inline std::string bateria_czas(int m) {
  return m < 60 ? esphome::str_sprintf("%d min", m) : m < 300 ? esphome::str_sprintf("%d h %02d min", m / 60, m % 60)
         : m < 2880 ? esphome::str_sprintf("%d h", (m + 30) / 60) : esphome::str_sprintf("%d dni", m / 1440);
}
// dwa wiersze: pomiary i co się dzieje
inline std::string bateria_opis() {
  #ifdef Z_LICZNIK
  if (!bateria.jest() && bateria.miernik()) return TL("miernik mierzy\ninne urzadzenie");
  #endif
  if (!bateria.jest()) return TL("miernik nie odpowiada\nstuknij: co sprawdzic");
  if (bateria.adc) return esphome::str_sprintf("%.2f V\n", bateria.v) + (bateria.z_baterii() ? TL("pracuje z baterii") : bateria.laduje() ? TL("laduje sie") : TL("na ladowarce"));
  std::string t = esphome::str_sprintf("%.2f V   %.0f mA   %.2f W\n", bateria.v, fabsf(bateria.i), fabsf(bateria.w));
  if (!bateria.ogniw()) return t + TL("to nie jest napiecie ogniwa");
  if (fabsf(bateria.sr_i) < 15) return t + (bateria.proc > 99 ? TL("naladowana, na ladowarce") : TL("zasilanie z ladowarki"));
  const int m = bateria.zostalo();
  if (bateria.laduje()) return t + (m >= 0 ? TL("naladowanie za ") + bateria_czas(m) : std::string(TL("laduje sie")));
  return t + (m >= 0 ? TL("jeszcze ") + bateria_czas(m) : std::string(TL("pracuje z baterii")));
}
inline std::string bateria_proc_txt() { return bateria.jest() && !std::isnan(bateria.proc) ? esphome::str_sprintf("%.0f%%", bateria.proc) : std::string("--"); }
inline void odswiez_bat_pasek() {
  if (!kui.bat) return;
  u_txt(kui.bat, bateria_proc_txt());
  u_kolor(kui.bat, bateria_kolor());
  u_bar(kui.bat_bar, bateria.proc, bateria_kolor());
}

#ifdef Z_REK_OT
// do 1000 ppm dobrze, od 1400 warto przewietrzyć
inline uint32_t co2_kolor(int c) { return c >= 1400 ? 0xFF8060 : c >= 1000 ? 0xFFD166 : 0xFFFFFF; }
// v0.83: własny układ kafelków (kafelki.h)
inline int kaf_bme() {
  #ifdef Z_BME
  return bme.miejsce();
  #else
  return -1;
  #endif
}
#ifdef Z_LICZNIK
inline std::string lic_nazwa(int i);
inline void karta_licznika(Karta &k, int i);
#endif
inline bool kafel_jest(int k) {
  switch (k) {
    case KF_CIS:
      #ifdef Z_BME
      return bme.jest();
      #else
      return false;
      #endif
    case KF_DWOR: case KF_DZIS: case KF_JUTRO: return internet.jest();
    case KF_BIEG: return sync_modul.swieze(M_REKUPERACJA);
    case KF_CO2: return sync_modul.swieze(M_REKUPERACJA) && rek.co2();
    case KF_LICZ1: case KF_LICZ2:
      #ifdef Z_LICZNIK
      return liczniki[k - KF_LICZ1].wl();
      #else
      return false;
      #endif
    default: return cz_jest(k);
  }
}
// w ustawieniach: to, co działa, i to, co użytkownik zostawił na ekranie
inline bool kafel_na_liscie(int k) { return kafel_jest(k) || kafle.widac(kafle.gdzie(k)); }
inline std::string kafel_nazwa(int k) {
  if (k < pogoda::CZUJNIKI) return pogoda::NAZWY[k];
  if (*kafle.nazwa(k)) return kafle.nazwa(k);
  static const char *const N[KF_ILE - KF_CIS] = {"Cisnienie", "Na dworze", "Dzis", "Jutro", "Bieg rek.", "CO2", "Licznik", "Licznik"};
  #ifdef Z_LICZNIK
  if (k >= KF_LICZ1) return lic_nazwa(k - KF_LICZ1);
  #endif
  return TL(N[k - KF_CIS]);
}
inline void karta_kafla(Karta &k, int nr) {
  k = {"", "", "--", 0x8A949E};
  const bool jest = kafel_jest(nr);
  if (nr < pogoda::CZUJNIKI) {
    if (jest) karta_czujnika(k, nr);
    k.akcja = A_SZCZ0 + nr;
  } else if (nr == KF_CIS) {
    #ifdef Z_BME
    if (jest) karta_cisnienia(k);
    #endif
    k.akcja = A_CISWYK;
  } else if (nr <= KF_JUTRO) {
    if (jest) karta_pogody(k, nr - KF_DWOR);
    k.akcja = A_PROGNOZA;
  #ifdef Z_LICZNIK
  } else if (nr >= KF_LICZ1) {
    karta_licznika(k, nr - KF_LICZ1);
  #endif
  } else {
    if (jest && nr == KF_CO2) {
      const int c = rek.co2();
      k = {"", c >= 1400 ? TL("przewietrz") : "ppm", std::to_string(c), co2_kolor(c)};
    } else if (jest) {
      const int t = rek.d.u.tryb;
      const bool ot = rek.ot_jest(esphome::millis()) && rek.ot.nawiew >= 0;
      k = {"", rek.d.wietrz ? std::string(TL("wietrzenie")) : ot ? esphome::str_sprintf("%d m3/h", rek.ot.nawiew) : std::string(""),
           t == TRYB_OFF ? "OFF" : t ? std::to_string(t < TRYB_OFF ? t : t - 1) : "Auto"};
    }
    k.akcja = A_REK_OT;
  }
  k.n = kafel_nazwa(nr);
}
// co prawa strona pokazuje sama - od tego zaczyna się własny układ
inline int kafle_teraz(uint8_t *t) {
  int n = 0, czujnikow = 0;
  const int kart = Kafle::MIEJSC - kafel_jest(KF_CIS);
  for (int i = 0; i < pogoda::CZUJNIKI; i++)
    if (cz_jest(i) && ++czujnikow && n < kart) t[n++] = i;
  if (internet.jest() && czujnikow < 3)
    for (int i = 0; i < (czujnikow == 2 ? 1 : 3) && n < (czujnikow ? kart : Kafle::MIEJSC); i++) t[n++] = KF_DWOR + i;
  if (czujnikow && kafel_jest(KF_CIS)) t[n++] = KF_CIS;
  return n;
}
#endif

// ---------------------------------------------------------------------
//  Zegar
// ---------------------------------------------------------------------
// v0.95: układ z dużymi kaflami - gdy jest własny czujnik, a prawa strona jest na "auto" i nikt jej nie ułożył sam
inline bool zegar_duzy(Strona &s, int co, time_t budzik) {
  if (co != Z_AUTO || sync_modul.rola != M_ODBIOR) return false;
  #ifdef Z_REK_OT
  if (kafle.wlasny()) return false;
  #endif
  for (int i = 0; i < pogoda::CZUJNIKI && s.ncz < 4; i++)
    if (cz_jest(i)) s.cz[s.ncz++] = i;
  if (!s.ncz) return false;
  s.nl = s.np = 0;
  s.l[0] = {};
  s.tryb = "";
  if (koc.czas_ok) {
    struct tm a;
    localtime_r(&koc.teraz, &a);
    s.tryb = TL(DZIEN_TXT[a.tm_wday]);
    s.stan = esphome::str_sprintf("%d ", a.tm_mday) + TL(MIES_TXT[a.tm_mon]);
  }
  if (budzik) {
    struct tm a;
    localtime_r(&budzik, &a);
    Karta &k = s.lewa();
    k.w = godz_txt(budzik);
    k.o = TL(DZIEN_TXT[a.tm_wday]);
  }
  // dół: kłopot innego modułu, ubranie, pogoda, a bez niej opis innych modułów
  s.adol = A_PROGNOZA;
  uint32_t kol = 0xC8D0D8;
  const std::string inne = inne_tekst(s.nl ? 1 : 3, M_ROL, kol);
  if (tryb_dzieci() && internet.jest()) {
    s.tekst = ubranie(internet.p.teraz, internet.p.max[0], internet.p.kod_dnia[0], internet.p.opad[0]);
    s.kt = 0xFFD166;
  } else if (kol == 0xFF5050 || !internet.jest()) {
    s.tekst = inne;
    s.kt = kol;
    if (!inne.empty()) s.adol = A_MODULY;
  }
  if (s.nl && !s.tekst.empty()) s.nl = 0;  // budzik i długi opis się nie mieszczą
  return true;
}
inline void dane_zegar(Strona &s) {
  s.nazwa = uklad.u.nazwa;
  s.tryb = TL("zegar");
  s.ad = A_BUDZIKI;
  s.duze = "--:--";
  s.stan = TL("czekam na czas z sieci");
  if (koc.czas_ok) {
    struct tm a;
    localtime_r(&koc.teraz, &a);
    s.duze = godz_txt(koc.teraz);
    s.stan = std::string(TL(DZIEN_TXT[a.tm_wday])) + esphome::str_sprintf(", %d ", a.tm_mday) + TL(MIES_TXT[a.tm_mon]);
    s.ks = 0x8FD3FF;
  }
  // pod datą: najbliższy budzik, stan własnej funkcji albo drugi budzik
  time_t b[BUDZIKOW] = {};
  for (int i = 0; koc.czas_ok && i < BUDZIKOW; i++) b[i] = uklad.nastepny(i, koc.teraz);
  auto budzik = [&](Karta &k, int i) { k = {i ? TL("Nastepny") : TL("Budzik"), "", bud_txt(b[i]), 0xFFD166}; k.akcja = A_BUDZIKI; };
  int n = 0;
  if (b[0]) budzik(s.lewa(), n++);
  bool al = false;
  const uint8_t r = sync_modul.rola;
  if (r == M_KOCIOL) {
    static const char *const T[4] = {"Piec", "Piec pali", "Piec podtrz.", "Piec stoi"};
    s.lewa() = {T[koc.tryb()], koc_kg(koc.s->zasobnik_kg), stopnie(kui.o.woda)};
  } else if (r == M_AKWARIUM) {
    for (const auto &c : akw.d.c)
      if (c.jest && c.pilnowany) { s.lewa() = {TL("Akwarium"), "", stopnie(c.t), c.alarm ? 0xFF5050u : 0x9BE38Fu}; break; }
  } else if (r == M_REKUPERACJA) {
    s.lewa() = {TL("Rekuperacja"), std::isnan(rek.d.sprawnosc) ? std::string("") : esphome::str_sprintf("odzysk %.0f%%", rek.d.sprawnosc), TL(tryb_txt(rek.d.u.tryb))};
  }
  if (r != M_ODBIOR && s.nl > n) {
    opis_wlasny(al);
    if (al) s.l[s.nl - 1].kw = 0xFF5050;
    s.l[s.nl - 1].akcja = A_GLOWNY0 + G_WLASNY;
  }
  if (s.nl < 2 && b[n]) budzik(s.lewa(), n), n++;
  if (!s.nl) {
    s.lewa() = {TL("Budzik"), "", TL("brak"), 0x8A949E};
    s.l[0].akcja = A_BUDZIKI;
  }
  int co = uklad.u.prawa;
  if (zegar_duzy(s, co, b[0])) return;
  // prawa strona: czujniki, moduły albo budziki; "auto" = to, co jest
  #ifdef Z_REK_OT
  if (kafle.wlasny() && co == Z_AUTO) {
    for (int m = 0; m < kafle.z.ile; m++)
      if (kafle.widac(m)) karta_kafla(s.prawa(), kafle.nr(m));
    if (s.np) co = Z_ILE;  // wszystko ukryte: jak dotąd
  }
  #endif
  if (co == Z_AUTO || co == Z_CZUJNIKI) {
    int ile = 0, j = -1, kart = 4;
    #ifdef Z_BME
    kart -= bme.jest();  // ostatnia karta dla ciśnienia
    #endif
    for (int i = 0; i < pogoda::CZUJNIKI; i++)
      if (cz_jest(i)) {
        karta_czujnika(s.prawa(), i);
        j = i;
        ile++;
      }
    if (co == Z_AUTO && internet.jest() && ile && ile < 3) {  // mało czujników: obok pogoda
      for (int i = 0; i < (ile == 1 ? 3 : 1) && s.np < kart; i++) karta_pogody(s.prawa(), i);
    } else if (ile == 1 && !std::isnan(kui.wh[j])) {
      auto w = cz_dzis(j);
      s.p[0].o = cz_zakres(j);
      s.prawa() = {TL("Wilgotnosc"), w.h_ok ? esphome::str_sprintf("%.0f - %.0f%%", w.hmin, w.hmax) : std::string(""), esphome::str_sprintf("%.0f%%", kui.wh[j])};
      s.p[1].akcja = A_SZCZ0 + j;
    }
    #ifdef Z_BME
    if (kart < 4 && ile && s.np < 4) karta_cisnienia(s.prawa());
    #endif
  }
  if ((co == Z_POGODA || (co == Z_AUTO && !s.np)) && internet.jest())
    for (int i = 0; i < (co == Z_POGODA ? 4 : 3); i++) karta_pogody(s.prawa(), i);
  if (co == Z_POGODA && !s.np) s.prawa() = {TL("Pogoda"), uklad.u.miasto, "--"}, s.p[0].akcja = A_PROGNOZA;
  if (co == Z_MODULY || (co == Z_AUTO && !s.np))
    for (int i = 0; i < Synchro::MODULOW && s.np < 4; i++)
      if (sync_modul.obecny(sync_modul.moduly[i]) && sync_modul.moduly[i].rola != M_ODBIOR) karta_modulu(s.prawa(), i);
  if (co == Z_BUDZIKI || (co == Z_AUTO && !s.np))
    for (; n < BUDZIKOW && b[n] && s.np < 5; n++) budzik(s.prawa(), n);
  if (!s.np) karta_pusta(s.prawa(), TL("Czujniki"), TL("podlacz DHT / DS18")), s.p[0].w = "";
  s.tekst = inne_tekst(3, M_ROL, s.kt);
  if (s.tekst.empty()) s.tekst = TL("Brak innych modulow w sieci");
  if (bateria.wl) {  // moduł z baterią: jej stan zamiast opisu innych modułów
    s.dol = D_BATERIA;
    s.adol = A_BATERIA;
    s.kt = 0xC8D0D8;
    s.tekst = bateria_opis();
  }
  if (tryb_dzieci()) {  // v0.39: zamiast baterii i innych modułów - co na siebie włożyć
    s.dol = D_TEKST;
    s.adol = A_PROGNOZA;
    s.kt = 0xFFD166;
    s.tekst = internet.jest() ? ubranie(internet.p.teraz, internet.p.max[0], internet.p.kod_dnia[0], internet.p.opad[0]) : std::string(TL("Milego dnia!"));
    if (bateria.slaba()) s.tekst = TL("Slaba bateria - popros o ladowarke"), s.kt = 0xFF5050;
  }
}

// ---------------------------------------------------------------------
//  Budowa i odświeżanie wspólnego układu
// ---------------------------------------------------------------------
#include "zegar_ekran.h"
inline void naglowek(lv_obj_t *s, bool zegar) {
  const lv_font_t *F12 = &lv_font_montserrat_12, *F14 = &lv_font_montserrat_14;
  kui.nazwa = u_napis_xy(s, 6, 0, "", F14, 0xFFFFFF);
  kui.podnazwa = u_napis_xy(s, 6, 15, "", F12, 0x8AB4F8);
  for (auto *o : {kui.nazwa, kui.podnazwa}) {
    lv_obj_set_width(o, zegar ? 122 : 230);
    lv_label_set_long_mode(o, LV_LABEL_LONG_CLIP);
  }
  if (zegar) {
    kui.czas = u_napis_xy(s, 134, 3, "--:--", &lv_font_montserrat_20, 0xFFFFFF);
    kui.data = u_napis_xy(s, 192, 9, "", F12, 0x8FD3FF);
  }
  kui.osoba = u_napis_xy(s, zegar ? 192 : 140, 16, "", F12, 0xFFD166);
  lv_obj_set_width(kui.osoba, zegar ? 50 : 96);
  lv_label_set_long_mode(kui.osoba, LV_LABEL_LONG_CLIP);
  if (!zegar) lv_obj_set_style_text_align(kui.osoba, LV_TEXT_ALIGN_RIGHT, 0);
  ikony_stanu(s, {241, 267, 293, -1}, 26, 7);
}
// v0.66: małe imię zalogowanego domownika pod datą (bez daty: na końcu drugiej linii)
inline void podpisz_osobe() {
  if (!kui.osoba) return;
  const std::string &t = pogoda::pokaz ? std::string() : wyniki.kto();
  if (t == lv_label_get_text(kui.osoba)) return;
  lv_label_set_text(kui.osoba, t.c_str());
  if (kui.data) lv_obj_set_y(kui.data, t.empty() ? 9 : 2);
}
inline void podpisz_naglowek(const Strona &s) {
  u_txt(kui.nazwa, s.nazwa);
  u_txt(kui.podnazwa, std::string(kui.wersja) + "  " + s.tryb);
}
// duża liczba z jednostką, wyśrodkowana nad linią stanu
inline void utworz_duze(lv_obj_t *s) {
  lv_obj_t *k = u_pole(s, &st_pusty);  // całe pole jest klikalne
  lv_obj_set_pos(k, 4, 31);
  lv_obj_set_size(k, 158, 72);
  lv_obj_add_event_cb(k, akcja_nr_cb, LV_EVENT_CLICKED, (void *) (intptr_t) 0);
  kui.duze = u_napis_xy(k, 0, 0, "", &pogoda::cyfry_48, 0xFFFFFF);
  kui.jedn = u_napis_xy(k, 0, 27, "", &lv_font_montserrat_20, 0xFFFFFF);
  kui.stan = u_napis_xy(k, 0, 54, "", &lv_font_montserrat_14, 0xC8D0D8);
  lv_obj_set_width(kui.stan, 158);
  lv_label_set_long_mode(kui.stan, LV_LABEL_LONG_CLIP);
  lv_obj_set_style_text_align(kui.stan, LV_TEXT_ALIGN_CENTER, 0);
}
inline void odswiez_duze(const Strona &s) {
  kui.akc[0] = s.ad;
  if (strcmp(lv_label_get_text(kui.duze), TL(s.duze.c_str())) != 0 || strcmp(lv_label_get_text(kui.jedn), TL(s.jedn.c_str())) != 0) {
    const int a = szer_tekstu(&pogoda::cyfry_48, s.duze), b = s.jedn.empty() ? 0 : szer_tekstu(&lv_font_montserrat_20, s.jedn) + 5;
    const int x = std::max(0, (158 - a - b) / 2);
    u_txt(kui.duze, s.duze);
    u_txt(kui.jedn, s.jedn);
    lv_obj_set_x(kui.duze, x);
    lv_obj_set_x(kui.jedn, x + a + 5);
  }
  u_kolor(kui.duze, s.kd);
  u_kolor(kui.jedn, s.kd);
  const lv_font_t *f = szer_tekstu(&lv_font_montserrat_14, s.stan) > 156 ? &lv_font_montserrat_12 : &lv_font_montserrat_14;
  if (lv_obj_get_style_text_font(kui.stan, LV_PART_MAIN) != f) lv_obj_set_style_text_font(kui.stan, f, 0);
  u_txt(kui.stan, s.stan);
  u_kolor(kui.stan, s.ks);
}
inline void utworz_kafel(lv_obj_t *s, KafUI &k, int x, int y, int w, int h, int nr) {
  lv_obj_t *o = u_pole(s, &st_karta);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, barwa(0x2C3846), LV_STATE_PRESSED);
  lv_obj_add_event_cb(o, akcja_nr_cb, LV_EVENT_CLICKED, (void *) (intptr_t) nr);
  const lv_font_t *F12 = &lv_font_montserrat_12;
  k.waski = h < 30;
  k.n = u_napis(o, "", F12, 0x8FD3FF);
  k.o = u_napis(o, "", F12, 0xC8D0D8);
  k.w = u_napis(o, "", h >= 60 ? &pogoda::cyfry_28 : h >= 45 ? &lv_font_montserrat_20 : &lv_font_montserrat_16, 0xFFFFFF);
  k.fw = lv_obj_get_style_text_font(k.w, LV_PART_MAIN);
  lv_obj_set_style_text_align(k.w, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_align(k.n, LV_ALIGN_LEFT_MID, 0, 0);
  if (k.waski) {  // nazwa, wartość, dopisek w jednym wierszu
    lv_obj_align(k.w, LV_ALIGN_LEFT_MID, 48, 0);
    lv_obj_align(k.o, LV_ALIGN_RIGHT_MID, 0, 0);
  } else {
    lv_obj_align(k.o, LV_ALIGN_LEFT_MID, 0, 8);
    lv_obj_align(k.w, LV_ALIGN_RIGHT_MID, 0, 0);
  }
}
inline void odswiez_kafel(KafUI &k, const Karta &d, int nr) {
  kui.akc[nr] = d.akcja;
  u_txt(k.n, d.n);
  u_txt(k.o, d.o);
  if (!k.waski) {
    const int y = d.o.empty() ? 0 : -7;
    if (lv_obj_get_style_y(k.n, LV_PART_MAIN) != y) lv_obj_set_y(k.n, y);
  }
  // dwa wiersze małą czcionką; długie słowa nie mieszczą się w dużych cyfrach
  const lv_font_t *f = d.w.find('\n') != std::string::npos ? &lv_font_montserrat_12
                       : k.fw == &pogoda::cyfry_28 && d.w.find_first_of("abcdefghijklmnoprstuwyz") != std::string::npos ? &lv_font_montserrat_20 : k.fw;
  // za szerokie obok nazwy i dopisku, np. "1004 hPa" przy "Cisnienie" albo "-3 / 12°" przy "deszcz 80%": mniejsze cyfry
  if (!k.waski) {
    const int miejsce = lv_obj_get_style_width(lv_obj_get_parent(k.w), LV_PART_MAIN) - 16 - std::max(szer_tekstu(&lv_font_montserrat_12, d.n), szer_tekstu(&lv_font_montserrat_12, d.o));
    if (f == &pogoda::cyfry_28 && szer_tekstu(f, d.w) > miejsce) f = &lv_font_montserrat_20;
    if (f == &lv_font_montserrat_20 && szer_tekstu(f, d.w) > miejsce) f = &lv_font_montserrat_16;
  }
  if (lv_obj_get_style_text_font(k.w, LV_PART_MAIN) != f) lv_obj_set_style_text_font(k.w, f, 0);
  u_txt(k.w, d.w);
  u_kolor(k.n, d.kn);
  u_kolor(k.w, d.kw);
}
inline void utworz_uklad(lv_obj_t *s, const Strona &d) {
  if (d.ncz) return utworz_zegar(s, d);
  kui.ncz = 0;
  kui.nl = d.nl;
  kui.np = d.np;
  kui.dol = d.dol;
  naglowek(s, kui.co != V_ZEGAR);
  utworz_duze(s);
  for (int i = 0; i < d.nl; i++) utworz_kafel(s, kui.kl[i], 4, 106 + i * 39, 158, d.nl == 1 ? 73 : 34, 1 + i);
  for (int i = 0; i < d.np; i++) {
    const int h = (145 - 4 * (d.np - 1)) / d.np;
    utworz_kafel(s, kui.kp[i], 166, 34 + i * (h + 4), 150, h, 3 + i);
  }
  lv_obj_t *k = u_kafel(s, 4, 182, 254, 54, A_NIC);
  lv_obj_remove_event_cb(k, akcja_cb);
  lv_obj_add_event_cb(k, akcja_nr_cb, LV_EVENT_CLICKED, (void *) (intptr_t) 8);
  if (d.dol == D_TEKST) {
    kui.tekst = u_napis_xy(k, 0, -2, "", &lv_font_montserrat_12, 0xC8D0D8);
    lv_obj_set_width(kui.tekst, 244);
    lv_label_set_long_mode(kui.tekst, LV_LABEL_LONG_CLIP);
  } else if (d.dol == D_BATERIA) {
    kui.bat = u_napis_xy(k, 0, 1, "", &pogoda::cyfry_28, 0xFFFFFF);
    kui.tekst = u_napis_xy(k, 74, -1, "", &lv_font_montserrat_12, 0xC8D0D8);
    lv_obj_set_width(kui.tekst, 170);
    lv_label_set_long_mode(kui.tekst, LV_LABEL_LONG_CLIP);
    kui.bat_bar = u_pasek(k, 7);
    lv_obj_set_pos(kui.bat_bar, 0, 36);
    lv_obj_t *p = u_pole(k, &st_pusty);  // procent otwiera wykres, reszta kafla dane
    lv_obj_set_pos(p, -5, -5);
    lv_obj_set_size(p, 76, 54);
    lv_obj_set_style_bg_color(p, barwa(0x8FD3FF), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(p, LV_OPA_20, LV_STATE_PRESSED);
    lv_obj_add_event_cb(p, akcja_cb, LV_EVENT_CLICKED, (void *) (intptr_t) A_BATWYKRES);
  } else if (d.dol == D_DOBY) {
    kui.doby = k;
    kui.doby_suma = 0;
    lv_obj_add_event_cb(k, doby_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  } else {
    kui.mini = k;
    kui.mini_ms = 0;
    mini_wyczysc();
    lv_obj_add_event_cb(k, mini_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
    kui.mini_l = u_napis_xy(k, 0, -3, "", &lv_font_montserrat_12, 0xC8D0D8);
    kui.mini_p = u_napis(k, "", &lv_font_montserrat_12, 0xC8D0D8);
    lv_obj_align(kui.mini_p, LV_ALIGN_TOP_RIGHT, 0, -3);
  }
  u_zebatka(s);
}

// ---------------------------------------------------------------------
//  Rekuperacja
// ---------------------------------------------------------------------
// v0.27: 6 dużych kafli (4 punkty, odzysk, ciśnienie z BMP) i 2 rzędy po 5 przycisków na dole
//   Auto  1  2  3  OFF
//   Wietrz 2  Wietrz 3  Harmon.  Boost  Ustawienia
#ifdef Z_REK_OT
inline std::string rek_ot_liczba(int16_t x) { return x == INT16_MIN ? std::string("--") : esphome::str_sprintf("%d", x); }
inline const char *rek_ot_opor() {  // C3 i C6 z instrukcji: wentylator na stałym ciśnieniu; przy fladze usterki to już nie opór
  const RekOt &o = rek.ot;
  if (o.stan != 255 && o.stan & 1) return "";
  return o.kod == 3 ? TL("Duzy opor nawiewu: sprawdz czerpnie i filtr") : o.kod == 6 ? TL("Duzy opor wywiewu: sprawdz filtr i wyrzutnie") : "";
}
// ekran "Parametry": 9 kafli i opis, wszystko zmierzone przez rekuperator
inline void buduj_rek_ot(lv_obj_t *l) {
  static const char *const N[9] = {"Nawiew", "Wywiew", "Wentylatory", "Cisn. nawiewu", "Cisn. wywiewu", "Kod", "Z dworu", "Z domu", "Roznica"};
  static const uint32_t K[9] = {0x8FD3FF, 0xFF9F80, 0x9BE38F, 0x8FD3FF, 0xFF9F80, 0xC8A2FF, 0x8FD3FF, 0xFF9F80, 0x9BE38F};
  lv_obj_t *r = nullptr;
  for (int i = 0; i < 9; i++) {
    if (i % 3 == 0) r = u_rzad(l, 60);
    lv_obj_t *k = u_kafel(r, 0, 0, 98, 58, i == 0 ? A_AKW0 + REK_OT0 + 2 : i == 3 || i == 4 ? A_AKW0 + REK_OT0 + i - 3 : A_NIC);  // wykres z 7 dni
    u_napis_xy(k, 0, -7, N[i], &lv_font_montserrat_12, K[i]);
    kui.wart[i] = u_napis_xy(k, 0, 5, "--", &pogoda::cyfry_28, 0xFFFFFF);
    kui.wart[9 + i] = u_napis_xy(k, 0, 33, "", &lv_font_montserrat_12, 0xC8D0D8);
  }
  lv_obj_t *k = u_karta(l, "Stan", 0xFFD166);
  kui.wart[18] = u_opis(k, "", 0xE6EBF0);
  if (!std::isnan(rek.dod.bmp_p)) u_przycisk_szer(l, "Wykres cisnienia powietrza", LV_EVENT_CLICKED, A_AKW0 + REK_CIS);
}
inline void odswiez_rek_ot() {
  const RekOt &o = rek.ot;
  const bool ok = rek.ot_jest(esphome::millis()), lacze = ok && o.flagi & 1;
  auto st = [](int16_t x) { return x == INT16_MIN ? std::string("--") : esphome::str_sprintf("%.1f°", x / 10.0f); };
  auto pr = [](uint8_t x) { return x == 255 ? std::string("--") : esphome::str_sprintf("%d%%", x); };
  const bool temp = o.dwor != INT16_MIN && o.dom != INT16_MIN;
  const std::string w[9] = {rek_ot_liczba(o.nawiew), rek_ot_liczba(o.wywiew), pr(o.moc), rek_ot_liczba(o.cisn_naw), rek_ot_liczba(o.cisn_wyw),
                            o.kod == 255 ? std::string("--") : esphome::str_sprintf("%d", o.kod), st(o.dwor), st(o.dom), st(temp ? (int16_t) (o.dom - o.dwor) : INT16_MIN)};
  const std::string d[9] = {"m3/h", "m3/h", TL("zadane ") + pr(o.zadane), "Pa", "Pa", o.kod == 0 ? TL("bez usterki") : "", "", "", TL("dom - dwor")};
  for (int i = 0; i < 9; i++) {
    u_txt(kui.wart[i], lacze ? w[i] : std::string("--"));
    u_txt(kui.wart[9 + i], d[i]);
  }
  const char *op = rek_ot_opor();
  u_kolor(kui.wart[3], lacze && o.kod == 3 ? 0xFFD166 : 0xFFFFFF);
  u_kolor(kui.wart[4], lacze && o.kod == 6 ? 0xFFD166 : 0xFFFFFF);
  std::string t;
  if (!ok) t = TL("Brak danych z modulu przy rekuperatorze.");
  else if (!lacze) t = TL("Rekuperator nie odpowiada przez OpenTherm.");
  else {
    t = *op ? std::string(op) : o.kod && o.kod != 255 ? esphome::str_sprintf("Usterka, kod %d: sprawdz wyswietlacz rekuperatora", o.kod) : std::string(TL("Pracuje bez usterek"));
    t += "\n" + std::string(TL("Filtr: ")) + (o.stan == 255 ? TL("nie sprawdzany") : o.stan & 0x20 ? TL("do wymiany") : TL("bez uwag"));
    t += "\n" + esphome::str_sprintf("Nastawy biegow: %s / %s / %s m3/h", rek_ot_liczba(o.u[0]).c_str(), rek_ot_liczba(o.u[1]).c_str(), rek_ot_liczba(o.u[2]).c_str());
    if (rek.co2()) t += "\n" + esphome::str_sprintf("CO2 w pokoju: %d ppm", rek.co2());
    if (o.dobre + o.zle) t += "\n" + esphome::str_sprintf("Dobrych odpowiedzi: %.1f%% z %u", 100.0f * o.dobre / (o.dobre + o.zle), (unsigned) (o.dobre + o.zle));
  }
  u_txt(kui.wart[18], t);
}
#endif
inline void rek_kafel5_cb(lv_event_t *) {
  #ifdef Z_REK_OT
  if (rek.ot_jest(esphome::millis())) return kui.akcja(A_REK_OT);
  #endif
  kui.akcja(A_AKW0 + REK_CIS);
}
inline void utworz_rekuperacje(lv_obj_t *s) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  kui.nl = kui.np = 0;
  kui.dol = D_LINIA;  // bez dolnego pola tekstu
  naglowek(s, true);
  // kolumny: czerpnia / wyciąg, nawiew / wyrzut, odzysk / ciśnienie
  static const char *const N[6] = {"Czerpnia", "Nawiew", "Wyciag", "Wyrzut", "Odzysk", "Cisnienie"};
  static const uint32_t K[6] = {0x8FD3FF, 0x8FD3FF, 0xFF9F80, 0xFF9F80, 0x9BE38F, 0xC8A2FF};
  static const int KOL[6] = {0, 1, 0, 1, 2, 2}, RZAD[6] = {0, 0, 1, 1, 0, 1};
  for (int i = 0; i < 6; i++) {
    const int akcja = i < REK_PUNKTOW ? A_AKW0 + i : i == 4 ? A_AKW_WYKRES : A_AKW0 + REK_CIS;
    lv_obj_t *k = u_kafel(s, 4 + KOL[i] * 105, 31 + RZAD[i] * 67, 101, 63, i == 5 ? A_NIC : akcja);
    if (i == 5) lv_obj_add_event_cb(k, rek_kafel5_cb, LV_EVENT_CLICKED, nullptr);
    kui.rk_n[i] = u_napis_xy(k, 0, -7, N[i], F12, K[i]);
    kui.rk_w[i] = u_napis_xy(k, 0, 6, "--", &pogoda::cyfry_28, 0xFFFFFF);
    kui.rk_o[i] = u_napis_xy(k, 0, 36, "", F12, 0xC8D0D8);
    for (lv_obj_t *o : {kui.rk_n[i], kui.rk_w[i], kui.rk_o[i]}) {
      lv_obj_set_width(o, 91);
      lv_label_set_long_mode(o, LV_LABEL_LONG_CLIP);
    }
  }
  static const char *const T[10] = {"Auto", "1", "2", "3", "OFF", "Wietrz 2", "Wietrz 3", "Harmon.", "Boost", LV_SYMBOL_SETTINGS};
  for (int i = 0; i < 10; i++) {
    lv_obj_t *b;
    if (i == 7) b = u_przycisk(s, T[i], akcja_cb, LV_EVENT_CLICKED, A_HARM, 0, F12);
    else if (i == 9) b = u_przycisk(s, T[i], akcja_cb, LV_EVENT_CLICKED, A_MENU, 0x1E88E5, &lv_font_montserrat_20);
    else b = u_przycisk(s, T[i], rek_cb, LV_EVENT_CLICKED, i < 8 ? i : 7, 0, i < 5 ? &lv_font_montserrat_14 : F12);
    kui.rb[i] = b;
    lv_obj_set_pos(b, 4 + (i % 5) * 63, 166 + (i / 5) * 37);
    lv_obj_set_size(b, 60, 34);
    lv_obj_set_style_pad_hor(b, 2, 0);
    lv_obj_set_style_text_align(lv_obj_get_child(b, 0), LV_TEXT_ALIGN_CENTER, 0);
  }
}
inline void odswiez_rekuperacje() {
  const RekDane &d = rek.d;
  const bool ok = sync_modul.swieze(M_REKUPERACJA);
  Strona s;
  podpisz(s, M_REKUPERACJA, TL("Rekuperacja"));
  // nagłówek: co robi teraz i co dalej
  std::string h = harm_opis();
  s.tryb = !ok ? std::string(TL("brak danych")) : d.wietrz ? esphome::str_sprintf("wietrzenie %d", d.wietrz + rek.piec_biegow()) : d.boost ? std::string("boost") : std::string(TL(tryb_txt(d.u.tryb)));
  if (ok && !h.empty()) s.tryb += ", " + h;
  podpisz_naglowek(s);

  // 4 punkty: temperatura duża, pod nią wilgotność albo min / max dziś
  for (int i = 0; i < REK_PUNKTOW; i++) {
    const RekPunkt &p = d.p[i];
    u_txt(kui.rk_w[i], ok ? stopnie(p.t) : std::string("--"));
    u_kolor(kui.rk_w[i], i == PR_WYRZUT && d.obl ? 0xFF5050 : 0xFFFFFF);
    std::string o;
    if (ok && !std::isnan(p.h)) o = esphome::str_sprintf("wilg. %.0f%%", p.h);
    else if (ok && !std::isnan(p.tmin)) o = esphome::str_sprintf("%.0f° .. %.0f°", p.tmin, p.tmax);
    u_txt(kui.rk_o[i], o);
    u_kolor(kui.rk_o[i], i == PR_WYCIAG && ok && d.u.boost_wl && !std::isnan(p.h) && p.h >= d.u.prog_boost ? 0xFFD166 : 0xC8D0D8);
  }
  // odzysk: procent i stan (komunikat, brak połączenia, oblodzenie, alarm innego modułu, przepływ)
  u_txt(kui.rk_w[4], !ok || std::isnan(d.sprawnosc) ? std::string("--%") : esphome::str_sprintf("%.0f%%", d.sprawnosc));
  u_kolor(kui.rk_w[4], d.obl ? 0xFF5050 : 0xFFFFFF);
  std::string st;
  uint32_t ks = 0xC8D0D8;
  if ((int32_t) (kui.komunikat_do - esphome::millis()) > 0) {
    st = kui.komunikat;
    ks = 0xFFD166;
  } else if (!ok) {
    st = sync_modul.znajdz(M_REKUPERACJA) ? TL("lacze...") : TL("szukam w sieci...");
    ks = 0xFFD166;
  } else if (d.u.przekazniki && !d.ekspander) {
    st = TL("EKSPANDER!");
    ks = 0xFF5050;
  } else if (d.obl) {
    st = TL("OBLODZENIE!");
    ks = 0xFF5050;
  } else if (obcy_alarm(s)) {
    st = s.stan;
    ks = s.ks;
  } else {
    int m3h = rek.przeplyw();
    #ifdef Z_REK_OT
    if (rek.ot_jest(esphome::millis()) && rek.ot.nawiew >= 0) m3h = rek.ot.nawiew;  // zmierzony zamiast ustawionego
    #endif
    st = esphome::str_sprintf("%d m3/h, %.0f W", m3h, rek.moc());
  }
  u_txt(kui.rk_o[4], st);
  u_kolor(kui.rk_o[4], ks);
  // ciśnienie i temperatura z BMP przy rekuperatorze
  #ifdef Z_BME
  RekDod x = rek.dod;
  if (std::isnan(x.bmp_p) && bme.jest()) x.bmp_p = bme.o.hpa, x.bmp_t = bme.o.temp;  // czujnik przy tym module
  #else
  const RekDod &x = rek.dod;
  #endif
  u_txt(kui.rk_w[5], ok && !std::isnan(x.bmp_p) ? esphome::str_sprintf("%.0f", x.bmp_p) : std::string("--"));
  u_txt(kui.rk_o[5], ok && !std::isnan(x.bmp_p) ? "hPa" + (std::isnan(x.bmp_t) ? std::string("") : esphome::str_sprintf(",  %.1f°", x.bmp_t))
                                                 : std::string(TL("brak BMP")));
  #ifdef Z_REK_OT
  // OpenTherm: opór w kanałach jest ważniejszy niż ciśnienie powietrza (to zostaje na ekranie parametrów)
  const bool ot = ok && rek.ot_jest(esphome::millis());
  u_txt(kui.rk_n[5], ot ? TL("Parametry") : TL("Cisnienie"));
  if (ot) {
    u_txt(kui.rk_w[5], rek_ot_liczba(rek.ot.nawiew));
    u_txt(kui.rk_o[5], *rek_ot_opor() ? std::string(TL("duzy opor!")) : "m3/h, " + rek_ot_liczba(rek.ot.cisn_naw) + "/" + rek_ot_liczba(rek.ot.cisn_wyw) + " Pa");
  }
  u_kolor(kui.rk_o[5], ot && *rek_ot_opor() ? 0xFFD166 : 0xC8D0D8);
  // CO2 w pokoju zamiast przepływu, który jest też obok, pod odzyskiem
  const int co2 = ot ? rek.co2() : 0;
  if (co2) {
    u_txt(kui.rk_n[5], TL("CO2 w pokoju"));
    u_txt(kui.rk_w[5], std::to_string(co2));
    if (!*rek_ot_opor()) u_txt(kui.rk_o[5], "ppm, " + rek_ot_liczba(rek.ot.cisn_naw) + "/" + rek_ot_liczba(rek.ot.cisn_wyw) + " Pa");
  }
  u_kolor(kui.rk_w[5], co2_kolor(co2));
  #endif

  // przyciski
  u_przycisk_kolor(kui.rb[7], d.u.harm_wl ? 0x1E88E5 : 0x37474F);
  u_przycisk_kolor(kui.rb[8], d.boost ? 0xE09000 : d.u.boost_wl ? 0x1E88E5 : 0x37474F);
  #ifdef Z_REK_OT
  if (rek.piec_biegow()) {  // "1: 40" .. "5: 160", OFF, wietrzenie na godzinę (rek_cb)
    for (int i = 0; i < 5; i++) {
      u_txt(lv_obj_get_child(kui.rb[i], 0), std::to_string(i + 1) + ": " + std::to_string(rek.m3h(i + 1)));
      u_przycisk_kolor(kui.rb[i], d.u.tryb == (i < 3 ? i + 1 : i + 2) || (i == 1 && !d.u.tryb) ? 0x1E88E5 : 0x37474F);
    }
    u_przycisk_kolor(kui.rb[5], d.u.tryb == TRYB_OFF ? 0xB23A3A : 0x37474F);
    u_txt(lv_obj_get_child(kui.rb[5], 0), d.u.tryb == TRYB_OFF ? TL("Wlacz") : "OFF");
    u_przycisk_kolor(kui.rb[6], d.wietrz ? 0x1E88E5 : 0x37474F);
    u_txt(lv_obj_get_child(kui.rb[6], 0), d.wietrz ? esphome::str_sprintf("%u:%02u", (unsigned) (d.wietrz_s / 60), (unsigned) (d.wietrz_s % 60))
                                                   : esphome::str_sprintf("Wietrz %d", 4));
    return;
  }
  static const char *const T[4] = {"Auto", "1", "2", "3"};
  for (int i = 0; i < 4; i++) u_txt(lv_obj_get_child(kui.rb[i], 0), T[i]);
  #endif
  for (int i = 0; i < 4; i++) u_przycisk_kolor(kui.rb[i], d.u.tryb == i ? 0x1E88E5 : 0x37474F);
  u_przycisk_kolor(kui.rb[4], d.u.tryb == TRYB_OFF ? 0xB23A3A : 0x37474F);
  u_txt(lv_obj_get_child(kui.rb[4], 0), d.u.tryb == TRYB_OFF ? TL("Wlacz") : "OFF");
  for (int i = 2; i <= 3; i++) {
    u_przycisk_kolor(kui.rb[3 + i], d.wietrz == i ? 0x1E88E5 : 0x37474F);
    u_txt(lv_obj_get_child(kui.rb[3 + i], 0), d.wietrz == i ? esphome::str_sprintf("%u:%02u", (unsigned) (d.wietrz_s / 60), (unsigned) (d.wietrz_s % 60))
                                                              : esphome::str_sprintf("Wietrz %d", i));
  }
}

inline void dane_widoku(Strona &s) {
  if (kui.co == V_KOCIOL) dane_kociol(s);
  else if (kui.co == V_AKWARIUM) dane_akwarium(s);
  else if (kui.co == V_CZUJNIKI) dane_czujniki(s);
  else if (kui.co == V_ZDALNE) dane_zdalne(s);
  else dane_zegar(s);
}
#ifdef Z_LICZNIK
inline void lic_gl_buduj(lv_obj_t *s);  // licznik_ekran.h
inline void lic_gl_odswiez();
inline void sam_buduj(lv_obj_t *s);
inline void sam_odswiez();
#endif
inline void utworz_glowna();
inline void odswiez_glowna();
inline void odswiez_doby() {
  if (!kui.doby) return;
  const uint32_t suma = koc.g->ost * 4096u + (uint32_t) lroundf(koc.dzis_kg() * 50) + koc.dzis();
  if (suma != kui.doby_suma) lv_obj_invalidate(kui.doby);
  kui.doby_suma = suma;
}
#ifdef Z_REK_OT
#include "kompozycje.h"
#endif
inline void utworz_strone();
inline void utworz_glowna() {
  if (!kui.strona || (kui.jest == kui.co && kui.komp_jest == kui.komp)) return;
  usun_glowna();
  style_przygotuj();
  kui.jest = kui.co;
  kui.komp_jest = kui.komp;
  #ifdef Z_REK_OT
  free(kmp.ui);
  kmp = {};
  if (!kui.komp) komp_ed = false;  // ekran główny (też po 90 s bez dotyku) kończy edycję
  kui.komp ? utworz_kompozycje(kui.strona) : utworz_strone();
  komp_kreski(kui.strona);
  #else
  utworz_strone();
  #endif
}
inline void utworz_strone() {
  if (kui.co == V_REKUPERACJA) return utworz_rekuperacje(kui.strona);
  #ifdef Z_LICZNIK
  if (kui.co == V_LICZNIK || kui.co == V_SAMOCHOD) {
    naglowek(kui.strona, true);
    kui.co == V_LICZNIK ? lic_gl_buduj(kui.strona) : sam_buduj(kui.strona);
    u_zebatka(kui.strona);
    return;
  }
  #endif
  #ifdef PILOT_RADIA
  if (kui.co == V_RADIO) {
    naglowek(kui.strona, true);
    pilot.buduj(kui.strona);
    u_zebatka(kui.strona);
    return;
  }
  #endif
  Strona s;
  dane_widoku(s);
  utworz_uklad(kui.strona, s);
}
inline void odswiez_glowna() {
  if (kui.jest == V_BRAK || kui.jest != kui.co || kui.komp != kui.komp_jest) return;
  podpisz_osobe();
  #ifdef Z_REK_OT
  komp_kreski_odswiez();
  if (kui.komp) return odswiez_kompozycje();
  #endif
  if (kui.co == V_REKUPERACJA) return odswiez_rekuperacje();
  #ifdef Z_LICZNIK
  if (kui.co == V_LICZNIK) return lic_gl_odswiez();
  if (kui.co == V_SAMOCHOD) return sam_odswiez();
  #endif
  #ifdef PILOT_RADIA
  if (kui.co == V_RADIO) {
    u_txt(kui.nazwa, std::string("Radio ") + (uklad.u.zrodlo[0] == '@' ? uklad.u.zrodlo + 1 : ""));
    u_txt(kui.podnazwa, kui.wersja);
    return pilot.odswiez();
  }
  #endif
  Strona s;
  dane_widoku(s);
  if (s.nl != kui.nl || s.np != kui.np || s.dol != kui.dol || s.ncz != kui.ncz) {  // przybył albo ubył kafelek
    usun_glowna();
    kui.jest = kui.co;
    utworz_uklad(kui.strona, s);
    #ifdef Z_REK_OT
    komp_kreski(kui.strona);
    #endif
    if (kui.po_budowie) kui.po_budowie();
    podpisz_osobe();
  }
  if (s.ncz) return odswiez_zegar(s);
  podpisz_naglowek(s);
  odswiez_duze(s);
  for (int i = 0; i < s.nl; i++) odswiez_kafel(kui.kl[i], s.l[i], 1 + i);
  for (int i = 0; i < s.np; i++) odswiez_kafel(kui.kp[i], s.p[i], 3 + i);
  kui.akc[8] = s.adol;
  if (kui.tekst) {
    u_txt(kui.tekst, s.tekst);
    u_kolor(kui.tekst, s.kt);
  }
  odswiez_bat_pasek();
  odswiez_doby();
  odswiez_mini();
}

// ---------------------------------------------------------------------
//  Menu
// ---------------------------------------------------------------------
struct Przycisk {
  const char *t;
  int akcja;
  uint32_t kol;
};
inline void u_menu(lv_obj_t *l, const Przycisk *p, int ile, int h = 28, const lv_font_t *f = &lv_font_montserrat_14) {
  lv_obj_t *r = nullptr;
  for (int i = 0; i < ile; i++) {
    if (i % 3 == 0) r = u_rzad(l, h);
    lv_obj_set_size(u_przycisk(r, p[i].t, akcja_cb, LV_EVENT_CLICKED, p[i].akcja, p[i].kol, f), 98, h);
  }
}
// kafelek z nazwą i opisem w rzędzie
inline lv_obj_t *u_kafel_opis(lv_obj_t *r, int w, int h, const std::string &n, const std::string &o, int akcja, bool wybrany) {
  lv_obj_t *k = u_kafel(r, 0, 0, w, h, akcja);
  if (wybrany) lv_obj_set_style_bg_color(k, barwa(0x1E88E5), 0);
  lv_obj_t *a = u_napis(k, n.c_str(), &lv_font_montserrat_14, 0xFFFFFF), *b = u_napis(k, o.c_str(), &lv_font_montserrat_12, 0xC8D0D8);
  lv_obj_align(a, LV_ALIGN_LEFT_MID, 0, -8);
  lv_obj_align(b, LV_ALIGN_LEFT_MID, 0, 8);
  for (auto *x : {a, b}) {
    if (wybrany) lv_obj_set_style_text_color(x, lv_color_white(), 0);  // na kolorze wyróżnienia, także w jasnych motywach
    lv_obj_set_width(x, w - 10);
    lv_label_set_long_mode(x, LV_LABEL_LONG_CLIP);
  }
  return k;
}
}  // namespace kolaj
#include "domownicy.h"  // panele domowników (używa u_menu)
namespace kolaj {
#ifdef Z_REK_OT
#include "kompozycje_edycja.h"
#endif
// v0.49: dom z daleka (zdalny.h) - odczyty i przyciski z Home Assistanta
inline std::string zdalny_stan(uint32_t &kolor) {
  static const char *const B[6] = {"", "Za malo wolnej pamieci", "Brak polaczenia z domem", "Zly adres", "Dom odrzucil zapytanie", "Zla odpowiedz"};
  kolor = 0x8FD3FF;
  const std::string w = zdalny.wiek(esphome::millis());
  if (zdalny.nacisnal >= 0) return TL("Wysylam...");
  if (zdalny.blad != Zdalny::OK) {
    kolor = 0xFFD166;
    return std::string(TL(B[zdalny.blad])) + (w.empty() ? "" : TL(", dane sprzed ") + w);
  }
  return w.empty() ? std::string(TL("Lacze z domem...")) : TL("Dane sprzed ") + w;
}
inline void odswiez_zdalny() {
  if (!kui.a[0]) return;
  uint32_t k;
  u_txt(kui.a[0], zdalny_stan(k));
  u_kolor(kui.a[0], k);
}
inline void buduj_zdalny(lv_obj_t *l) {
  if (!zdalny.jest()) {  // v0.84: dotknięte "Adres domu: brak"
    u_opis(l, "Adresu nie wpisuje sie w module ani na jego stronie. Wysyla go Home Assistant, gdy modul jest w domu.", 0xFFD166);
    u_opis(l, "1. Home Assistant musi miec adres z internetu zaczynajacy sie od https://\n"
              "2. Zainstaluj w nim dodatek Bociek, dom z daleka (instrukcja na stronie projektu)\n"
              "3. Uruchom tam akcje: polacz modul\n"
              "4. Tutaj pojawia sie odczyty z domu");
    return;
  }
  kui.a[0] = u_napis(l, "", &lv_font_montserrat_12, 0x8FD3FF);
  lv_obj_t *r = nullptr;
  for (int i = 0; i < zdalny.d.ile_o; i++) {
    if (i % 2 == 0) r = u_rzad(l, 40);
    u_kafel_opis(r, i == zdalny.d.ile_o - 1 && i % 2 == 0 ? 302 : 149, 40, zdalny.d.o[i].w, zdalny.d.o[i].n, A_NIC, false);
  }
  for (int i = 0; i < zdalny.d.ile_p; i++) {
    const auto &p = zdalny.d.p[i];
    if (i % 2 == 0) r = u_rzad(l, 40);
    u_kafel_opis(r, i == zdalny.d.ile_p - 1 && i % 2 == 0 ? 302 : 149, 40, p.n, p.stan == 1 ? TL("wlaczone") : p.stan ? TL("niedostepne") : TL("wylaczone"), p.stan > 1 ? A_NIC : A_ZDALNY0 + i, p.stan == 1);
  }
  odswiez_zdalny();
}
inline void buduj_menu(lv_obj_t *l) {
  if (domownicy.dzieci()) {
    static const Przycisk D[2] = {{"Gry", A_GRY, 0}, {"Pogoda", A_PROGNOZA, 0}};
    lv_obj_t *r = u_rzad(l, 90);
    for (auto &p : D) lv_obj_set_size(u_przycisk(r, p.t, akcja_cb, LV_EVENT_CLICKED, p.akcja, p.kol, &lv_font_montserrat_20), 149, 90);
    u_przycisk_szer(l, "Domownicy i serwis (PIN)", LV_EVENT_CLICKED, A_DOM, 0);
    return;
  }
  // v0.42: ekran, dźwięk, Wi-Fi i restart są w Ustawieniach, dziennik i Info też (v0.64), Webasto i rekuperator w Ustaw funkcje
  static const Przycisk P[] = {{"Ustawienia", A_USTAWIENIA, 0}, {"Gry", A_GRY, 0}, {"Domownicy", A_DOM, 0},
                                 {"Blokada", A_DOTYK_BLOK, 0}, {"Wygas ekran", A_EKRAN_WYLACZ, 0}};
  // v0.93: GPS i kompas tylko w Ustawienia -> Czujniki, bateria
  // v0.62: całość na jednej stronie; "Dom z daleka" jest w "Wybierz modul", tak jak radio
  static const int ILE = sizeof(P) / sizeof(P[0]);
  const bool ciasno = ILE > 6 || kui.co == V_KOCIOL || kui.co == V_AKWARIUM || kui.co == V_REKUPERACJA;  // dodatkowy rząd klawiszy
  #if defined(Z_GPS) || defined(Z_LICZNIK)
  Przycisk G[ILE + 4];
  std::copy(P, P + ILE, G);
  int ile = ILE;
  #ifdef Z_LICZNIK
  if (liczniki[0].wl() || liczniki[1].wl()) G[ile++] = {"Licznik", A_LICZNIKI, 0};
  #endif
  #ifdef Z_CAN
  if (can.wl()) G[ile++] = {"CAN", A_CAN, 0};
  #endif
  u_menu(l, G, ile, ciasno || ile > 6 ? 26 : 34, &lv_font_montserrat_12);
  #else
  const int ile = ILE;
  u_menu(l, P, ILE, ciasno ? 26 : 34, &lv_font_montserrat_12);
  #endif
  if (ile == 5 && lv_obj_get_child_count(lv_obj_get_child(l, 1)) == 2)  // dwa w drugim rzędzie: na całą szerokość
    for (int i = 0; i < 2; i++) lv_obj_set_width(lv_obj_get_child(lv_obj_get_child(l, 1), i), 149);
  if (domownicy.jest(domownicy.osoba)) {  // kto jest zalogowany
    lv_obj_t *n = lv_obj_get_child(lv_obj_get_child(lv_obj_get_child(l, 0), 2), 0);
    const std::string imie = domownicy.u.o[domownicy.osoba].imie;
    u_txt(n, ciasno ? LV_SYMBOL_OK " " + imie : TL("Domownicy") + ("\n" LV_SYMBOL_OK " " + imie));
    lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
  }
  u_napis(l, "EKRAN GLOWNY", &lv_font_montserrat_12, 0xFFD166);
  lv_obj_t *r = u_rzad(l, 42);
  const Modul *m = uklad.u.zrodlo[0] ? sync_modul.wybrany_modul() : sync_modul.znajdz(uklad.u.odczyt);
  u_kafel_opis(r, 98, 42, TL("Zegar"), TL("i pogodynka"), A_GLOWNY0 + G_ZEGAR, uklad.u.glowny == G_ZEGAR);
  u_kafel_opis(r, 98, 42, TL("Odczyt"), m ? nazwa_modulu(*m) : uklad.u.zrodlo[0] == '@' ? std::string("Radio ") + (uklad.u.zrodlo + 1) : uklad.u.zrodlo[0] ? std::string(uklad.u.zrodlo) : std::string(TL(FUNKCJA_TXT[uklad.u.odczyt % M_ROL])), A_GLOWNY0 + G_ODCZYT,
               uklad.u.glowny == G_ODCZYT);
  u_kafel_opis(r, 98, 42, TL("Wlasny"), sync_modul.rola == M_ODBIOR && !funkcja() ? TL("czujniki") : TL(funkcja_txt()), A_GLOWNY0 + G_WLASNY,
               uklad.u.glowny == G_WLASNY);
  static const Przycisk U[3] = {{"Ustaw zegar", A_BUDZIKI, 0}, {"Wybierz modul", A_MODULY, 0}, {"Ustaw funkcje", A_FUNKCJA, 0}};
  u_menu(l, U, 3, ciasno ? 30 : 42, &lv_font_montserrat_12);
  // klawisze tego, co właśnie widać na ekranie głównym
  static const Przycisk K[4] = {{"Wegiel", A_ZASYP, 0}, {"Spalanie", A_SPALANIE, 0}, {"Porcja", A_PORCJA, 0}, {"Popiol", A_POPIOL, 0}};
  static const Przycisk W[2] = {{"Wykres", A_AKW_WYKRES, 0}, {"Harmonogram", A_HARM, 0}};
  if (kui.co == V_KOCIOL) {
    r = u_rzad(l, 28);
    for (const auto &x : K) lv_obj_set_size(u_przycisk(r, x.t, akcja_cb, LV_EVENT_CLICKED, x.akcja, 0, &lv_font_montserrat_12), 72, 28);
  }
  if (kui.co == V_AKWARIUM) u_menu(l, W, 1);
  if (kui.co == V_REKUPERACJA) u_menu(l, W, 2, 28, &lv_font_montserrat_12);
}

// ---------------------------------------------------------------------
//  Wybór modułu do odczytu: funkcyjne jako kafelki, pozostałe w wąskich wierszach
// ---------------------------------------------------------------------
// moduł można wybrać do odczytu, gdy ma funkcję albo (v0.20+) własne czujniki
inline bool do_wyboru(const Modul &m) { return m.rola < M_ROL && (m.rola != M_ODBIOR || m.czujnikow); }
inline uint32_t moduly_podpis() {  // zmienia się, gdy przybędzie moduł albo zmieni się to, co o nim widać na liście
  uint32_t x = 1;
  for (const auto &m : sync_modul.moduly) {
    x = x * 31 + (sync_modul.na_liscie(m) ? m.rola + 1 + (m.wysw[0] ? 8 : 0) + (m.czujnikow ? 16 : 0) + (sync_modul.obecny(m) ? 32 : 0) : 0);
    for (const char *c = m.ekran; *c && sync_modul.obecny(m); c++) x = x * 33 + *c;
  }
  #ifdef PILOT_RADIA
  x = x * 31 + pilot.podpis();
  #endif
  return x;
}
inline void buduj_moduly(lv_obj_t *l) {
  kui.podpis = moduly_podpis();
  const lv_font_t *F12 = &lv_font_montserrat_12;
  int n = 0, reszta = 0;
  lv_obj_t *r = nullptr;
  for (int i = 0; i < Synchro::MODULOW; i++) {
    const Modul &m = sync_modul.moduly[i];
    if (!sync_modul.na_liscie(m)) continue;
    if (!do_wyboru(m)) {
      reszta++;
      continue;
    }
    if (n % 2 == 0) r = u_rzad(l, 40);
    const bool ten = uklad.u.glowny == G_ODCZYT && (uklad.u.zrodlo[0] ? strcmp(uklad.u.zrodlo, m.nazwa) == 0 : uklad.u.odczyt == m.rola);
    lv_obj_t *k = u_kafel_opis(r, 149, 40, nazwa_modulu(m), sync_modul.obecny(m) ? std::string(m.opis) : m.straz.opis(), A_MODUL0 + i + 1, ten);
    if (n < KOC_ZAL) kui.zal[n] = lv_obj_get_child(k, 1);
    if (m.ekran[0] && sync_modul.obecny(m)) {  // w rogu: co ten moduł teraz pokazuje
      const std::string e = std::string(LV_SYMBOL_EYE_OPEN " ") + m.ekran;
      const int sz = std::min(86, szer_tekstu(F12, m.ekran) + 20);
      lv_obj_t *o = u_napis(k, e.c_str(), F12, 0x8FD3FF);
      if (ten) lv_obj_set_style_text_color(o, lv_color_white(), 0);
      lv_obj_set_width(o, sz);
      lv_label_set_long_mode(o, LV_LABEL_LONG_CLIP);
      lv_obj_align(o, LV_ALIGN_TOP_RIGHT, 0, -1);
      lv_obj_set_width(lv_obj_get_child(k, 0), 139 - sz - 3);
    }
    n++;
  }
  auto dodatkowy = [&](const std::string &nazwa, const std::string &opis, int akcja, bool ten) {  // to, co nie jest modułem z sieci
    if (n % 2 == 0) r = u_rzad(l, 40);
    u_kafel_opis(r, 149, 40, nazwa, opis, akcja, ten);
    n++;
  };
  if (zdalny.jest()) dodatkowy(TL("Dom z daleka"), TL("przez internet"), A_ZDALNY, false);
  #ifdef PILOT_RADIA
  bool radio = false;
  for (int i = 0; i < (int) pilot.g.size() && i <= A_PILOT_WEZ_OST - A_PILOT_WEZ0; i++) {
    const auto &x = pilot.g[i];
    if (!x.jest) continue;
    radio = true;
    dodatkowy("Radio " + x.nazwa, x.gra ? TL("gra") : TL("zatrzymane"), A_PILOT_WEZ0 + i,
              uklad.u.glowny == G_ODCZYT && uklad.u.zrodlo[0] == '@' && x.nazwa == uklad.u.zrodlo + 1);
  }
  if (!radio) u_opis(l, "Radio pojawi sie tutaj, gdy zobaczy je Home Assistant.");
  #endif
  if (!n) u_opis(l, "Nie widac modulow do odczytu. Szukam - ogloszenia przychodza co 5 sekund.");
  if (!reszta) return;
  u_napis(l, "POZOSTALE", F12, 0xFFD166);
  lv_obj_t *k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
  static const int X[3] = {0, 84, 206}, W[3] = {80, 118, 88};
  for (int i = 0; i < 3; i++) {
    kui.a[i] = u_napis_xy(k, X[i], 0, "", F12, i == 0 ? 0xFFFFFF : i == 1 ? 0xC8D0D8 : 0x8FD3FF);
    lv_obj_set_width(kui.a[i], W[i]);
    lv_label_set_long_mode(kui.a[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_line_space(kui.a[i], 2, 0);
  }
}
inline void przebuduj(void *);
inline void odswiez_moduly() {
  if (kui.podpis != moduly_podpis()) {
    lv_async_call(przebuduj, nullptr);
    return;
  }
  int n = 0;
  std::string a, b, c;
  for (const auto &m : sync_modul.moduly) {
    if (!sync_modul.na_liscie(m)) continue;
    const bool cisza = !sync_modul.obecny(m);
    const std::string opis = cisza ? m.straz.opis() : std::string(m.opis);
    if (do_wyboru(m)) {
      const bool ten = uklad.u.glowny == G_ODCZYT && (uklad.u.zrodlo[0] ? strcmp(uklad.u.zrodlo, m.nazwa) == 0 : uklad.u.odczyt == m.rola);
      if (n < KOC_ZAL) u_txt(kui.zal[n], opis);
      if (n < KOC_ZAL && !ten) u_kolor(kui.zal[n], m.alarm || cisza ? 0xFF5050 : 0xC8D0D8);
      n++;
      continue;
    }
    a += (a.empty() ? "" : "\n") + nazwa_modulu(m);
    b += (b.empty() ? "" : "\n") + (cisza ? opis : m.opis2[0] && strstr(m.opis, "°") == nullptr ? std::string(m.opis2) : std::string(m.opis));
    c += (c.empty() ? "" : "\n") + (m.ekran[0] && !cisza ? std::string(LV_SYMBOL_EYE_OPEN " ") + m.ekran : std::string(" "));
  }
  u_txt(kui.a[0], a);
  u_txt(kui.a[1], b);
  u_txt(kui.a[2], c);
  // starsze wersje nie mówią, co pokazują - wtedy całe miejsce jest na odczyty
  if (kui.a[1]) lv_obj_set_width(kui.a[1], c.find_first_not_of(" \n") == std::string::npos ? 206 : 118);
}

// ---------------------------------------------------------------------
//  Funkcja modułu
// ---------------------------------------------------------------------
// ekspander obsługuje tylko moduł z funkcją Kociol albo Rekuperacja (przy odczycie pieca widać stan ekspandera pieca)
inline bool magistrala_wlasna() {
  #ifdef Z_LICZNIK
  if (lic_we.ekspander()) return true;
  #endif
  return !sync_modul.podglad || sync_modul.rola == M_REKUPERACJA;
}
inline void buduj_funkcje(lv_obj_t *l) {
  u_napis(l, "FUNKCJA (przytrzymaj, zeby zmienic)", &lv_font_montserrat_12, 0xFFD166);
  static const char *const T[M_ROL + 2] = {"Kociol", "Brak", "Akwarium", "Rekuperator", "Licznik", "Samochod"};
  static const uint8_t F[] = {M_ODBIOR,
#ifdef Z_LICZNIK
                              M_ROL,  // licznik
#endif
                              M_REKUPERACJA,
#ifdef Z_LICZNIK
                              M_ROL + 1,  // samochód
#endif
                              M_AKWARIUM,
#ifndef BEZ_KOTLA
                              M_KOCIOL,  // pełny sterownik kotła; samo liczenie węgla jest w liczniku
#endif
  };
  lv_obj_t *r = nullptr;
  const int ile = sizeof(F), kol = ile == 4 ? 2 : 3, teraz = funkcja() ? M_ROL + funkcja() - F_LICZNIK : (int) sync_modul.rola;
  for (int i = 0; i < ile; i++) {
    if (i % kol == 0) r = u_rzad(l, 30);
    lv_obj_set_size(u_przycisk(r, T[F[i]], akcja_cb, LV_EVENT_LONG_PRESSED, A_ROLA0 + F[i], teraz == F[i] ? 0x1E88E5 : 0, &lv_font_montserrat_12),
                    kol == 2 ? 149 : ile == 5 && i > 2 ? 149 : 98, 30);
  }
  r = u_rzad(l, 40);
  u_kafel_opis(r, 149, 40, TL("Ustawienia funkcji"), TL(funkcja_txt()), A_UST_FUNKCJI, false);
  u_kafel_opis(r, 149, 40, TL("Nazwa i opis"), uklad.u.nazwa, A_NAZWA, false);
  u_napis(l, "CO JEST PODLACZONE", &lv_font_montserrat_12, 0xFFD166);
  int cz = 0;
  for (int i = 0; i < pogoda::CZUJNIKI; i++) cz += cz_jest(i);
  r = u_rzad(l, 40);
  u_kafel_opis(r, 149, 40, TL("Czujniki"), esphome::str_sprintf("dzialaja: %d", cz), A_CZUJNIKI, false);
  u_kafel_opis(r, 149, 40, TL("Magistrala"), !magistrala_wlasna() ? std::string(TL("nieuzywana")) : wejscia.adres ? esphome::str_sprintf("ekspander 0x%02X", (unsigned) wejscia.adres) : std::string(TL("ekspander: brak")), A_MAG, false);
  u_przycisk_szer(l, "Podlaczenia", LV_EVENT_CLICKED, A_PODLACZ);
  #ifdef Z_LICZNIK
  if (sync_modul.rola != M_ODBIOR)  // ten moduł ma inną funkcję, a liczyć może obok niej
    lv_obj_set_size(u_przycisk(u_rzad(l, 28), "Licznik obok tej funkcji", akcja_cb, LV_EVENT_CLICKED, A_LICZNIKI), lv_pct(100), 28);
  #endif
  u_napis(l, "INNE URZADZENIA W DOMU", &lv_font_montserrat_12, 0xFFD166);
  static const Przycisk S[] = {{"Webasto", A_WEBASTO, 0}, {"Rekuperator", A_REK_DOM, 0}};
  u_menu(l, S, 2);
}

// lista czujników: odczyt, zmiana nazwy, wybór głównego
inline void buduj_czujniki(lv_obj_t *l) {
  int n = 0;
  for (int i = 0; i < pogoda::CZUJNIKI; i++) {
    if (!cz_jest(i)) continue;
    n++;
    lv_obj_t *r = u_rzad(l, 28, &st_wiersz);
    kui.wart[i] = u_napis(r, "", &lv_font_montserrat_12, 0xFFFFFF);
    lv_obj_set_width(kui.wart[i], 10);
    lv_obj_set_flex_grow(kui.wart[i], 1);
    lv_obj_set_size(u_przycisk(r, "Nazwa", akcja_cb, LV_EVENT_CLICKED, A_NAZWA_CZ0 + i, 0, &lv_font_montserrat_12), 56, 24);
    lv_obj_set_size(u_przycisk(r, "Glowny", akcja_cb, LV_EVENT_CLICKED, A_GLOWNY_CZ0 + i, cz_glowny() == i ? 0x1E88E5 : 0, &lv_font_montserrat_12), 60, 24);
  }
  #ifdef Z_BME
  if (bme.wykryty()) {
    lv_obj_t *r = u_rzad(l, 28, &st_wiersz);
    kui.wart[pogoda::CZUJNIKI] = u_napis(r, "", &lv_font_montserrat_12, 0xFFFFFF);
    lv_obj_set_width(kui.wart[pogoda::CZUJNIKI], 10);
    lv_obj_set_flex_grow(kui.wart[pogoda::CZUJNIKI], 1);
    lv_obj_set_size(u_przycisk(r, "Wykres", akcja_cb, LV_EVENT_CLICKED, A_CISWYK, 0, &lv_font_montserrat_12), 60, 24);
  }
  if (bme.drugi()) {
    lv_obj_t *r = u_rzad(l, 28, &st_wiersz);
    kui.wart[pogoda::CZUJNIKI + 1] = u_napis(r, "", &lv_font_montserrat_12, 0xC8D0D8);
    lv_obj_set_width(kui.wart[pogoda::CZUJNIKI + 1], 10);
    lv_obj_set_flex_grow(kui.wart[pogoda::CZUJNIKI + 1], 1);
    lv_obj_set_size(u_przycisk(r, "Glowny", akcja_cb, LV_EVENT_CLICKED, A_CIS_ZAMIEN, 0, &lv_font_montserrat_12), 60, 24);
  }
  if (ruch.jest()) u_przycisk_szer(l, "Kompas i przechyl", LV_EVENT_CLICKED, A_RUCH);
  #endif
  if (!n) u_opis(l, "Nie wykryto czujnikow. DHT22 albo DS18B20 podlacza sie do IO22 i IO27; modul szuka ich sam co 10 sekund.");
  #ifdef Z_BME
  if (!bme.wykryty()) u_opis(l, "BMP280 / BME280 / BMP180 (I2C, 3.3V): SDA do IO27, SCL do IO22 albo SDA do IO23, SCL do IO19. Modul znajdzie go sam w pol minuty.");
  else u_opis(l, "Cisnienie jest zmierzone w miejscu czujnika. W prognozach pogody jest przeliczone na poziom morza, czyli wyzsze.");
  #endif
}
inline void odswiez_czujniki() {
  for (int i = 0; i < pogoda::CZUJNIKI; i++) {
    std::string t = std::string(pogoda::NAZWY[i]) + "   " + stopnie(kui.wt[i]);
    if (!std::isnan(kui.wh[i])) t += esphome::str_sprintf("  %.0f%%", kui.wh[i]);
    #ifdef Z_BME
    if (i == bme.miejsce()) {
      u_txt(kui.wart[i], t + "   " + bme.uklad());
      continue;
    }
    #endif
    const int p = i < pogoda::DS_PIERWSZY ? i : pogoda::czujniki.ds_pin(i - pogoda::DS_PIERWSZY);
    u_txt(kui.wart[i], t + esphome::str_sprintf("   IO%d", pogoda::czujniki.io(p)));
  }
  #ifdef Z_BME
  if (bme.wykryty())
    u_txt(kui.wart[pogoda::CZUJNIKI], std::string(TL("Cisnienie")) + (bme.jest() ? esphome::str_sprintf("   %.1f hPa   ", bme.o.hpa) + cis_zmiana() : std::string("   --")));
  if (bme.drugi() && kui.wart[pogoda::CZUJNIKI + 1])
    u_txt(kui.wart[pogoda::CZUJNIKI + 1], bme.uklad2() + (std::isnan(bme.o2.hpa) ? std::string("   --") : esphome::str_sprintf("   %.1f hPa   %.1f°", bme.o2.hpa, bme.o2.temp) +
                                              (bme.jest() ? esphome::str_sprintf("   (%+.1f)", bme.o2.hpa - bme.o.hpa) : std::string(""))));
  #endif
}

inline void buduj_magistrale(lv_obj_t *l) {
  lv_obj_t *k = u_karta(l, "EKSPANDER WEJSC (I2C: IO16, IO17)", 0x8AB4F8);
  kui.a[0] = u_opis(k, "", 0xE0E6EC);
  if (!magistrala_wlasna())
    u_opis(l, "Magistrala pracuje tylko z funkcja Kociol (wejscia podajnika, pompy i zasilania) albo Rekuperacja (przekazniki biegow).");
  // przyciski do grup ustawień, które dotyczą podłączeń
  Przycisk p[4];
  int n = 0;
  for (int i = 0; i < kui.spis(); i++)
    if (kui.poz[i].naglowek() && kui.poz[i].format && strchr("PZ", kui.poz[i].nazwa[0]) && n < 4 &&
        (strcmp(kui.poz[i].nazwa, "PODAJNIK") == 0 || strcmp(kui.poz[i].nazwa, "POMPA CO") == 0 || strcmp(kui.poz[i].nazwa, "ZASILANIE PIECA") == 0 ||
         strcmp(kui.poz[i].nazwa, "PRZEKAZNIKI") == 0))
      p[n++] = {kui.poz[i].format + 1, A_GRUPA0 + i, 0};
  if (n) u_menu(l, p, n);
}
inline void odswiez_magistrale() {
  if (!magistrala_wlasna()) return u_txt(kui.a[0], TL("nieuzywana w tym module"));
  u_txt(kui.a[0], std::string(wejscia.opis()) + "\n" + wejscia.bity() + TL("\nkazda cyfra to jedno wejscie: 0 = wlaczone, 1 = wylaczone"));
}

// ---------------------------------------------------------------------
//  Budziki
// ---------------------------------------------------------------------
inline std::string dni_txt(uint8_t d) {
  if (!d) return TL("raz");
  if (d == 0x7F) return TL("codziennie");
  if (d == 0x1F) return TL("pn - pt");
  if (d == 0x60) return TL("sb nd");
  std::string t;
  for (int i = 0; i < 7; i++)
    if (d >> i & 1) t += (t.empty() ? "" : " ") + std::string(TL(DZIEN2[(i + 1) % 7]));
  return t;
}
inline void buduj_budziki(lv_obj_t *l) {
  for (int i = 0; i < BUDZIKOW; i++) {
    lv_obj_t *r = u_rzad(l, 27, &st_wiersz);
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(r, akcja_cb, LV_EVENT_CLICKED, (void *) (intptr_t) (A_BUDZIK0 + i));
    kui.zal[i] = u_napis(r, "", &lv_font_montserrat_20, 0xFFFFFF);
    lv_obj_set_width(kui.zal[i], 64);
    kui.a[i] = u_napis(r, "", &lv_font_montserrat_12, 0xC8D0D8);
    lv_obj_set_width(kui.a[i], 10);
    lv_obj_set_flex_grow(kui.a[i], 1);
    lv_obj_t *b = u_przycisk(r, "", akcja_cb, LV_EVENT_CLICKED, A_BUDZIK_WL0 + i, 0, &lv_font_montserrat_12);
    lv_obj_set_size(b, 56, 24);
    kui.wart[i] = lv_obj_get_child(b, 0);
  }
  lv_obj_t *r = u_rzad(l, 33);
  static const int A[4] = {A_BUD_MEL, A_BUD_GLOS, A_DRZEMKA, A_PRAWA};
  for (int i = 0; i < 4; i++) {
    lv_obj_t *b = u_przycisk(r, "", akcja_cb, LV_EVENT_CLICKED, A[i], 0, &lv_font_montserrat_12);
    lv_obj_set_size(b, 73, 33);
    kui.wart[BUDZIKOW + i] = lv_obj_get_child(b, 0);
    lv_obj_set_style_text_align(kui.wart[BUDZIKOW + i], LV_TEXT_ALIGN_CENTER, 0);
  }
}
inline void odswiez_budziki() {
  for (int i = 0; i < BUDZIKOW; i++) {
    const Budzik &b = uklad.u.bud[i];
    if (!kui.zal[i]) return;
    u_txt(kui.zal[i], esphome::str_sprintf("%02d:%02d", b.g, b.m));
    u_kolor(kui.zal[i], b.wl ? 0xFFFFFF : 0x8A949E);
    u_txt(kui.a[i], dni_txt(b.dni));
    u_txt(kui.wart[i], b.wl ? TL("TAK") : TL("NIE"));
    u_przycisk_kolor(lv_obj_get_parent(kui.wart[i]), b.wl ? 0x1E88E5 : 0x37474F);
  }
  u_txt(kui.wart[BUDZIKOW], esphome::str_sprintf("Melodia\n%d", uklad.u.bud_mel % MELODII + 1));
  u_txt(kui.wart[BUDZIKOW + 1], esphome::str_sprintf("Glosnosc\n%d%%", uklad.u.bud_glos));
  u_txt(kui.wart[BUDZIKOW + 2], esphome::str_sprintf("Drzemka\n%d min", uklad.drzemka_min()));
  u_txt(kui.wart[BUDZIKOW + 3], std::string(TL("Obok\n")) + TL(PRAWA_TXT[uklad.u.prawa % Z_ILE]));
}
// zmiana jednego budzika: 0-3 = godzina -/+, minuta -/+; 10-16 dni tygodnia; 20 włącznik
inline void budzik_cb(lv_event_t *e) {
  Budzik &b = uklad.u.bud[kui.budzik % BUDZIKOW];
  const int n = dane(e);
  if (n < 2) b.g = (b.g + (n ? 1 : 23)) % 24;
  else if (n < 4) b.m = (b.m + (n == 3 ? 1 : 59)) % 60;
  else if (n < 20) b.dni ^= 1 << (n - 10);
  else b.wl = !b.wl;
  if (n < 20) b.wl = 1;
  uklad.zmien();
  odswiez_podrzedna();
}
inline void buduj_budzik(lv_obj_t *l) {
  lv_obj_t *r = u_rzad(l, 62, &st_karta);
  for (int i = 0; i < 4; i++) {
    lv_obj_t *b = u_przycisk(r, i % 2 ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, budzik_cb, LV_EVENT_SHORT_CLICKED, i);
    lv_obj_add_event_cb(b, budzik_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *) (intptr_t) i);
    lv_obj_set_size(b, 40, 46);
    if (i != 1) continue;
    kui.a[0] = u_napis(r, "", &pogoda::cyfry_36, 0xFFFFFF);
    lv_obj_set_width(kui.a[0], 10);
    lv_obj_set_flex_grow(kui.a[0], 1);
    lv_obj_set_style_text_align(kui.a[0], LV_TEXT_ALIGN_CENTER, 0);
  }
  r = u_rzad(l, 36);
  for (int i = 0; i < 7; i++) {
    lv_obj_t *b = u_przycisk(r, DZIEN2[(i + 1) % 7], budzik_cb, LV_EVENT_CLICKED, 10 + i);
    lv_obj_set_size(b, 39, 36);
    kui.wart[i] = b;
  }
  kui.a[1] = u_opis(l, "", 0xC8D0D8);
  lv_obj_t *b = u_przycisk(l, "", budzik_cb, LV_EVENT_CLICKED, 20);
  lv_obj_set_width(b, lv_pct(100));
  kui.a[2] = lv_obj_get_child(b, 0);
}
inline void odswiez_budzik() {
  const Budzik &b = uklad.u.bud[kui.budzik % BUDZIKOW];
  if (!kui.a[0]) return;
  u_txt(kui.a[0], esphome::str_sprintf("%02d:%02d", b.g, b.m));
  for (int i = 0; i < 7; i++) u_przycisk_kolor(kui.wart[i], b.dni >> i & 1 ? 0x1E88E5 : 0x37474F);
  time_t t = koc.czas_ok ? Uklad::kiedy(b, koc.teraz) : 0;
  u_txt(kui.a[1], std::string(b.dni ? TL("Dzwoni: ") + dni_txt(b.dni) : TL("Bez wybranych dni dzwoni jeden raz")) + (t ? TL("\nNajblizej: ") + koc_data(t) : std::string("\n")) +
                      TL("\nDzwiek wymaga glosnika, ekran zapali sie zawsze."));
  u_txt(kui.a[2], b.wl ? TL("Budzik: WLACZONY") : TL("Budzik: wylaczony"));
  u_przycisk_kolor(lv_obj_get_parent(kui.a[2]), b.wl ? 0x1E88E5 : 0x37474F);
}
// dzwoniący budzik zasłania cały ekran, niezależnie od tego, co jest otwarte
inline lv_obj_t *bud_okno = nullptr;
inline void bud_zamknij() {
  if (bud_okno) lv_obj_delete_async(bud_okno);
  bud_okno = nullptr;
}
inline void bud_cb(lv_event_t *e) {
  if (dane(e)) uklad.drzemka(koc.teraz);
  else uklad.wylacz();
  bud_zamknij();
}
inline void bud_pokaz() {
  if (bud_okno) return;
  style_przygotuj();
  lv_obj_t *o = bud_okno = u_pole(lv_layer_top(), &st_karta);
  lv_obj_set_pos(o, 0, 0);
  lv_obj_set_size(o, 320, 240);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_align(u_napis(o, "BUDZIK", &lv_font_montserrat_20, 0xFFD166), LV_ALIGN_TOP_MID, 0, 18);
  lv_obj_align(u_napis(o, godz_txt(koc.teraz).c_str(), &pogoda::cyfry_48, 0xFFFFFF), LV_ALIGN_TOP_MID, 0, 56);
  for (int i = 0; i < 2; i++) {
    lv_obj_t *b = u_przycisk(o, i ? esphome::str_sprintf("Drzemka %d min", uklad.drzemka_min()).c_str() : "Wylacz", bud_cb, LV_EVENT_CLICKED, i, i ? 0 : 0x2E7D32, &lv_font_montserrat_16);
    lv_obj_set_pos(b, i ? 160 : 5, 145);
    lv_obj_set_size(b, 145, 76);
  }
}

// ---------------------------------------------------------------------
//  Duże okno ostrzeżeń: z tego i z innych modułów, do potwierdzenia przyciskiem (ostrzezenia.h)
// ---------------------------------------------------------------------
inline lv_obj_t *ost_okno = nullptr, *ost_tekst = nullptr;
inline void ost_zamknij() {
  if (ost_okno) lv_obj_delete_async(ost_okno);
  ost_okno = ost_tekst = nullptr;
}
inline void ost_wyslij() {
  ostrz.do_wyslania([](const std::string &k, uint8_t rodzaj) {
    if (k != "bateria") sync_modul.rozumiem_wyslij(k.c_str(), rodzaj);
  });
}
inline void ost_cb(lv_event_t *) {
  ostrz.kliknieto();
  ost_wyslij();
  ost_zamknij();
}
// co sekundę; true = okno właśnie się pojawiło (trzeba zapalić ekran)
inline bool ostrzezenia(bool wlasne, const std::string &opis) {
  const bool dzieci = domownicy.dzieci();  // dziecko nie potwierdza ostrzeżeń za cały dom; zostaje tylko bateria tego modułu
  if (dzieci) wlasne = false;
  ostrz.poczatek(esphome::millis());
  if (wlasne) ostrz.dodaj(sync_modul.nazwa, uklad.u.nazwa, opis, 1);
  // "bateria" = bateria tego modułu, tylko tutaj
  if (bateria.slaba()) ostrz.dodaj("bateria", TL("Bateria"), TL("slaba, ") + bateria_proc_txt() + TL(" - podlacz ladowarke"), 1);
  for (int i = 0; i < Synchro::MODULOW && !dzieci; i++) {
    const auto &m = sync_modul.moduly[i];
    if (sync_modul.obecny(m) && m.alarm) ostrz.dodaj(m.nazwa, nazwa_modulu(m), m.opis, 2u << i, m.alarm);
    else if (sync_modul.zamilkl(m)) ostrz.dodaj(m.nazwa, nazwa_modulu(m), m.straz.opis(), 2u << i);
  }
  ostrz.koniec();
  ost_wyslij();
  const std::string &t = ostrz.tekst;
  if (t.empty() || uklad.u.bez_okna || bud_okno) {
    ost_zamknij();
    return false;
  }
  if (ost_okno) {
    u_txt(ost_tekst, t);
    return false;
  }
  style_przygotuj();
  lv_obj_t *o = ost_okno = u_pole(lv_layer_top(), &st_karta);
  lv_obj_set_pos(o, 0, 0);
  lv_obj_set_size(o, 320, 240);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_border_width(o, 4, 0);
  lv_obj_set_style_border_color(o, barwa(0xFF5050), 0);
  lv_obj_align(u_napis(o, LV_SYMBOL_WARNING " OSTRZEZENIE", &lv_font_montserrat_20, 0xFF5050), LV_ALIGN_TOP_MID, 0, 10);
  ost_tekst = u_napis_xy(o, 8, 48, t.c_str(), &lv_font_montserrat_16, 0xFFFFFF);
  lv_obj_set_size(ost_tekst, 286, 112);
  lv_label_set_long_mode(ost_tekst, LV_LABEL_LONG_WRAP);
  lv_obj_t *b = u_przycisk(o, "Rozumiem", ost_cb, LV_EVENT_CLICKED, 0, 0x2E7D32, &lv_font_montserrat_16);
  lv_obj_set_size(b, 180, 50);
  lv_obj_align(b, LV_ALIGN_BOTTOM_MID, 0, -8);
  return true;
}

// ---------------------------------------------------------------------
//  Raport dnia (raport.h): dane z kotła i pogody, wysyłany jak wiadomość na wszystkie moduły
// ---------------------------------------------------------------------
inline bool raport_czeka = false;  // rano: pogoda jest potrzebna, choć nikt na nią nie patrzy
inline bool raport_dane() {
  return koc.czas_ok && (sync_modul.podglad ? sync_modul.komplet() : !koc.nieuzywany());
}
inline bool raport_wyslij(time_t teraz) {
  DaneRaportu d;
  d.noc_kg = koc.ostatnia_noc();
  d.zostalo_kg = koc.s->zasobnik_kg;
  d.dni = koc.dni_do_konca();
  if (internet.jest()) {
    const PogodaNet &p = internet.p;
    d.dwor = p.teraz;
    d.min = p.min[0];
    d.max = p.max[0];
    d.niebo = pogoda_opis(p.kod_dnia[0]);
  }
  const std::string t = raport_tekst(d, teraz);
  return !t.empty() && wiadomosci.nadaj(esp_random() | 1, t, WIAD_OK, 180, esphome::millis());
}

// ---------------------------------------------------------------------
//  Wiadomości z Home Assistanta (wiadomosci.h): okno z przyciskami, jedna naraz
// ---------------------------------------------------------------------
inline lv_obj_t *wiad_okno = nullptr;
inline uint32_t wiad_id = 0;
inline void wiad_zamknij() {
  if (wiad_okno) lv_obj_delete_async(wiad_okno);
  wiad_okno = nullptr;
  wiad_id = 0;
}
inline void wiad_cb(lv_event_t *e) {
  if (wiadomosci.widoczne.empty() || wiadomosci.widoczne[0].id != wiad_id) return;  // okno już nieaktualne
  wiadomosci.kliknieto(dane(e), sync_modul.nazwa, esphome::millis());
  wiad_zamknij();
}
// co sekundę; true = pojawiła się nowa wiadomość (dźwięk, ekran)
inline bool wiadomosci_okno() {
  wiadomosci.tick(esphome::millis());
  if (wiadomosci.widoczne.empty() || uklad.u.bez_okna || domownicy.dzieci()) return wiad_zamknij(), false;
  const auto &w = wiadomosci.widoczne[0];
  if (wiad_okno && wiad_id == w.id) return false;
  wiad_zamknij();
  if (ost_okno || bud_okno) return false;  // najpierw ostrzeżenie i budzik
  style_przygotuj();
  wiad_id = w.id;
  lv_obj_t *o = wiad_okno = u_pole(lv_layer_top(), &st_karta);
  lv_obj_set_pos(o, 0, 0);
  lv_obj_set_size(o, 320, 240);
  lv_obj_set_style_radius(o, 0, 0);
  lv_obj_set_style_border_width(o, 4, 0);
  lv_obj_set_style_border_color(o, barwa(0x1E88E5), 0);
  lv_obj_align(u_napis(o, w.rodzaj == WIAD_PYTANIE ? "PYTANIE" : "WIADOMOSC", &lv_font_montserrat_20, 0x8FD3FF), LV_ALIGN_TOP_MID, 0, 10);
  lv_obj_t *n = u_napis_xy(o, 8, 44, w.tekst.c_str(), &lv_font_montserrat_16, 0xFFFFFF);
  lv_obj_set_size(n, 286, 116);
  lv_label_set_long_mode(n, LV_LABEL_LONG_WRAP);
  struct P { const char *t; int odp; uint32_t k; };
  static const P PYT[3] = {{"Tak", ODP_TAK, 0x2E7D32}, {"Nie", ODP_NIE, 0xB23A3A}, {"Pozniej", ODP_POZNIEJ, 0}};
  static const P INF[2] = {{"OK", ODP_OK, 0x2E7D32}, {"Pozniej", ODP_POZNIEJ, 0}};
  const bool pyt = w.rodzaj == WIAD_PYTANIE;
  const int ile = pyt ? 3 : 2, szer = pyt ? 94 : 144;
  for (int i = 0; i < ile; i++) {
    const P &p = pyt ? PYT[i] : INF[i];
    lv_obj_t *b = u_przycisk(o, p.t, wiad_cb, LV_EVENT_CLICKED, p.odp, p.k, &lv_font_montserrat_16);
    lv_obj_set_size(b, szer, 50);
    lv_obj_align(b, LV_ALIGN_BOTTOM_LEFT, 4 + i * (szer + 6), -6);
  }
  return true;
}

// ---------------------------------------------------------------------
//  Wpisywanie: nazwa modułu, opis, nazwa czujnika, sieć i hasło Wi-Fi
// ---------------------------------------------------------------------
enum CoWpis { W_NAZWA, W_OPIS, W_CZUJNIK, W_MIASTO, W_SIEC, W_HASLO, W_IMIE, W_KLAWISZ, W_KOD, W_LICZBA, W_WEJSCIE, W_KOMP };
struct Wpis {
  int co = W_NAZWA, nr = 0, strona = 0, wroc = 0;  // wroc: ekran po "Zapisz" i "Wroc", 0 = zwykły
  size_t maks = 19;
  bool ukryj = false;
  std::string t, siec;
};
inline Wpis wpis;

static const char *const KLAW_A[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
                                     "a", "s", "d", "f", "g", "h", "j", "k", "l", "-", "\n", "z", "x", "c", "v", "b", "n", "m", ",", ".", "_", "\n",
                                     "ABC", "#+=", "spacja", LV_SYMBOL_BACKSPACE, ""};
static const char *const KLAW_B[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                                     "A", "S", "D", "F", "G", "H", "J", "K", "L", "-", "\n", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "_", "\n",
                                     "abc", "#+=", "spacja", LV_SYMBOL_BACKSPACE, ""};
static const char *const KLAW_C[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n", "!", "@", "#", "$", "%", "^", "&", "*", "(", ")", "\n",
                                     "-", "_", "=", "+", "[", "]", "{", "}", "\\", "|", "\n", ";", ":", "'", "\"", "<", ">", "/", "?", "`", "~", "\n",
                                     "ABC", "abc", "spacja", LV_SYMBOL_BACKSPACE, ""};
inline void wpis_pokaz() {
  if (!kui.a[0]) return;
  std::string t = wpis.ukryj ? std::string(wpis.t.size(), '*') : wpis.t;
  while (t.size() > 1 && szer_tekstu(&lv_font_montserrat_14, t) > 166) t.erase(0, 1);  // widać koniec
  lv_label_set_text(kui.a[0], (t + "_").c_str());
}
inline void klaw_strona() {
  if (!kui.klaw) return;
  lv_buttonmatrix_set_map(kui.klaw, wpis.strona == 2 ? KLAW_C : wpis.strona ? KLAW_B : KLAW_A);
  static const uint8_t SZER[4] = {2, 2, 4, 2};
  for (int i = 0; i < 4; i++) lv_buttonmatrix_set_button_width(kui.klaw, 40 + i, SZER[i]);
}
inline void klaw_cb(lv_event_t *e) {
  const uint32_t nr = lv_buttonmatrix_get_selected_button(kui.klaw);
  if (nr == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char *t = lv_buttonmatrix_get_button_text(kui.klaw, nr);
  if (!t) return;
  if (nr == 43) {
    if (!wpis.t.empty()) wpis.t.pop_back();
  } else if (nr == 40 || nr == 41) {
    wpis.strona = strcmp(t, "ABC") == 0 ? 1 : strcmp(t, "abc") == 0 ? 0 : 2;
    lv_async_call([](void *) { klaw_strona(); }, nullptr);
    return;
  } else if (wpis.t.size() < wpis.maks) {
    wpis.t += nr == 42 ? " " : t;
  }
  wpis_pokaz();
}
#ifdef Z_LICZNIK
inline const char *lic_par_nazwa(int p);
inline std::string lic_par_jm(int p);
#endif
inline std::string nazwa_do_zmiany(int nr) {
  #ifdef Z_REK_OT
  return kafel_nazwa(nr);
  #else
  return pogoda::NAZWY[nr];
  #endif
}
inline void wpis_otworz(int co, int nr = 0, const std::string &siec = "") {
  wpis = {};
  wpis.co = co;
  wpis.nr = nr;
  wpis.siec = siec;
  wpis.maks = co == W_IMIE ? 15 : co == W_OPIS ? 31 : co == W_CZUJNIK || co == W_WEJSCIE || co == W_KOMP ? 11 : co == W_SIEC || co == W_MIASTO ? 32 : co == W_HASLO ? 64 : co == W_KOD ? 32 : 19;
  wpis.t = co == W_NAZWA ? uklad.u.nazwa : co == W_OPIS ? uklad.u.opis : co == W_CZUJNIK ? nazwa_do_zmiany(nr)
           : co == W_IMIE ? domownicy.u.o[nr].imie : co == W_KLAWISZ ? domownicy.przyciski(domownicy.osoba)[nr].napis : "";
  #ifdef Z_REK_OT
  if (co == W_KOMP) wpis.t = komp_do_zmiany();
  #endif
}
inline const char *buduj_wpis(lv_obj_t *l) {
  lv_obj_t *r = u_rzad(l, 30);
  lv_obj_t *p = u_pole(r, &st_karta);
  lv_obj_set_size(p, 184, 30);
  kui.a[0] = u_napis(p, "", &lv_font_montserrat_14, 0xFFFFFF);
  lv_obj_align(kui.a[0], LV_ALIGN_LEFT_MID, 0, 0);
  const bool dwa = wpis.co != W_CZUJNIK && wpis.co != W_SIEC && wpis.co != W_MIASTO && wpis.co < W_IMIE;
  static const char *const D[6] = {"Opis", "Nazwa", "", "", "", "Ukryj"};
  if (dwa) lv_obj_set_size(u_przycisk(r, D[wpis.co], akcja_cb, LV_EVENT_CLICKED, A_WPIS_DRUGI, 0, &lv_font_montserrat_12), 54, 30);
  lv_obj_set_size(u_przycisk(r, wpis.co == W_HASLO ? "Polacz" : wpis.co == W_SIEC ? "Dalej" : wpis.co == W_MIASTO ? "Szukaj" : "Zapisz", akcja_cb, LV_EVENT_CLICKED, A_WPIS_OK, 0x2E7D32,
                             &lv_font_montserrat_12), dwa ? 58 : 100, 30);
  lv_obj_t *k = kui.klaw = lv_buttonmatrix_create(l);
  lv_obj_set_size(k, lv_pct(100), 162);
  lv_obj_set_style_bg_opa(k, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(k, 0, 0);
  lv_obj_set_style_pad_all(k, 0, 0);
  lv_obj_set_style_pad_gap(k, 2, 0);
  lv_obj_set_style_radius(k, 5, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(k, barwa(0x37474F), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(k, barwa(0x1E88E5), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_text_color(k, lv_color_white(), LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(k, 0, LV_PART_ITEMS);
  klaw_strona();
  lv_obj_add_event_cb(k, klaw_cb, LV_EVENT_VALUE_CHANGED, nullptr);
  wpis_pokaz();
  static std::string tytul;
  #ifdef Z_LICZNIK
  if (wpis.co == W_LICZBA) return tytul = std::string(TL(lic_par_nazwa(wpis.nr))) + lic_par_jm(wpis.nr), tytul.c_str();
  #endif
  #ifdef Z_BME
  if (wpis.co == W_WEJSCIE) return wpis.nr >= 200 ? TL("Nazwa czujnika") : wpis.nr >= 100 ? TL("Nazwa wyjscia") : TL("Nazwa wejscia");
  #endif
  #ifdef Z_REK_OT
  if (wpis.co == W_KOMP) return komp_zazn >= 0 ? TL("Nazwa kafelka") : TL("Nazwa ekranu");
  #endif
  tytul = wpis.co == W_NAZWA ? TL("Nazwa modulu") : wpis.co == W_OPIS ? TL("Opis modulu") : wpis.co == W_CZUJNIK ? TL("Nazwa czujnika")
          : wpis.co == W_IMIE ? TL("Imie (puste = usun)") : wpis.co == W_KLAWISZ ? TL("Nazwa przycisku") : wpis.co == W_KOD ? TL("Kod z komputera") : wpis.co == W_MIASTO ? TL("Szukaj miasta") : wpis.co == W_SIEC ? TL("Nazwa sieci") : TL("Haslo: ") + wpis.siec;
  return tytul.c_str();
}

// ---------------------------------------------------------------------
//  Sieci Wi-Fi
// ---------------------------------------------------------------------
struct SiecWidoczna {
  char ssid[33];
  int8_t rssi;
  bool haslo;
};
inline SiecWidoczna wifi_lista[8];
inline int wifi_ile = 0;
inline uint32_t szuka_wifi_od = 0;        // start szukania
inline const char *const *wifi_stale = nullptr;  // sieci z programu (secrets.yaml)
inline bool wifi_zapisana(const char *s) {
  for (int i = 0; wifi_stale && i < 2; i++)
    if (strcmp(wifi_stale[i], s) == 0) return true;
  return false;
}
// Szukanie kanał po kanale (1-13), żeby licznik i pasek pokazywały prawdziwy postęp, a połączenie
// nie zrywało się: między kanałami radio wraca do swojej sieci. Bez połączenia ESPHome szuka samo,
// wtedy tylko zbieramy jego wyniki i nie wchodzimy mu w drogę.
constexpr int WIFI_KANALY = 13;
constexpr uint32_t WIFI_LIMIT = 9000;  // najdłużej tyle trwa całe szukanie
inline volatile bool wifi_gotowe = false;  // koniec skanu kanału (ustawia zadanie zdarzeń)
inline int wifi_kanal = 0;                 // 1-13 = trwa, 0 = jeszcze nie ruszyło
inline uint32_t wifi_krok = 0;             // start kanału
inline int wifi_widac = 0;                 // ile różnych sieci (lista mieści 8 najsilniejszych)
inline uint32_t wifi_skroty[40];
inline lv_timer_t *wifi_zegar = nullptr;
inline void przebuduj(void *);

inline void wifi_dopisz(const std::string &s, int8_t rssi, bool haslo) {
  if (s.empty()) return;
  uint32_t h = 2166136261u;
  for (char c : s) h = (h ^ (uint8_t) c) * 16777619u;
  if (std::find(wifi_skroty, wifi_skroty + wifi_widac, h) == wifi_skroty + wifi_widac && wifi_widac < 40) wifi_skroty[wifi_widac++] = h;
  int m = -1;
  for (int i = 0; i < wifi_ile; i++)
    if (s == wifi_lista[i].ssid) m = i;
  if (m >= 0) {
    wifi_lista[m].rssi = std::max(wifi_lista[m].rssi, rssi);
    return;
  }
  if (wifi_ile == 8) {  // zamiast najsłabszej
    m = 0;
    for (int i = 1; i < 8; i++)
      if (wifi_lista[i].rssi < wifi_lista[m].rssi) m = i;
    if (wifi_lista[m].rssi >= rssi) return;
  } else {
    m = wifi_ile++;
  }
  Uklad::ustaw(wifi_lista[m].ssid, sizeof(wifi_lista[m].ssid), s);
  wifi_lista[m].rssi = rssi;
  wifi_lista[m].haslo = haslo;
}
inline void wifi_zbierz() {
  for (const auto &r : esphome::wifi::global_wifi_component->get_scan_result())
    if (!r.get_is_hidden()) wifi_dopisz(r.get_ssid().c_str(), r.get_rssi(), r.get_with_auth());
}
inline int wifi_postep() {
  if (!szuka_wifi_od) return 100;
  const int czas = (int) ((esphome::millis() - szuka_wifi_od) * 100 / WIFI_LIMIT);
  return std::min(99, wifi_kanal ? std::max(0, wifi_kanal - 1) * 100 / WIFI_KANALY : czas);
}
inline void wifi_koniec() {
  szuka_wifi_od = 0;
  wifi_kanal = 0;
  esphome::wifi::global_wifi_component->set_keep_scan_results(false);
  if (wifi_zegar) lv_timer_delete(wifi_zegar);
  wifi_zegar = nullptr;
  // sieci zapisane na ekranie, których teraz nie widać - żeby dało się je usunąć
  for (const auto &s : uklad.sieci) {
    bool jest = !s.ssid[0] || wifi_ile == 8;
    for (int i = 0; i < wifi_ile; i++) jest |= strcmp(wifi_lista[i].ssid, s.ssid) == 0;
    if (jest) continue;
    Uklad::ustaw(wifi_lista[wifi_ile].ssid, sizeof(wifi_lista[0].ssid), s.ssid);
    wifi_lista[wifi_ile].rssi = -127;
    wifi_lista[wifi_ile++].haslo = true;
  }
  std::sort(wifi_lista, wifi_lista + wifi_ile, [](const SiecWidoczna &a, const SiecWidoczna &b) { return a.rssi > b.rssi; });
  if (kui.otwarty == E_WIFI) lv_async_call(przebuduj, nullptr);
}
inline void odswiez_wifi();
inline void wifi_tik(lv_timer_t *) {
  using namespace esphome::wifi;
  const uint32_t t = esphome::millis();
  // wyjście z ekranu, łączenie z wybraną siecią i WPS kończą szukanie, żeby radio było dla nich
  if (t - szuka_wifi_od > WIFI_LIMIT || wps.trwa() || (kui.otwarty != E_WIFI && t - szuka_wifi_od > 600)) return wifi_koniec();
  if (!global_wifi_component->is_connected()) {
    wifi_kanal = 0;
    wifi_zbierz();
  } else if (!global_wifi_component->is_roaming_scan_active()) {
    static bool byl = false;  // komponent Wi-Fi przepisuje wyniki w swoim obiegu, więc odbieramy je tyknięcie później
    if (wifi_kanal && t - wifi_krok < 1000 && !(byl && wifi_gotowe)) {
      byl = wifi_gotowe;
      return odswiez_wifi();
    }
    byl = false;
    if (wifi_kanal) wifi_zbierz();
    if (wifi_kanal == WIFI_KANALY) return wifi_koniec();
    wifi_scan_config_t c = {};
    c.channel = wifi_kanal + 1;
    c.scan_time.active.min = 60;
    c.scan_time.active.max = 150;
    wifi_gotowe = false;
    if (esp_wifi_scan_start(&c, false) == ESP_OK) {
      wifi_kanal++;
      wifi_krok = t;
    }
  }
  odswiez_wifi();
}
inline void wifi_szukaj() {
  if (szuka_wifi_od || monitor.zajety()) return;  // już szuka - kolejne stuknięcia nie zaczynają od nowa
  static bool zdarzenie = false;
  if (!zdarzenie)
    zdarzenie = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_SCAN_DONE, [](void *, esp_event_base_t, int32_t, void *) { wifi_gotowe = true; },
                                           nullptr) == ESP_OK;
  wifi_ile = wifi_widac = wifi_kanal = 0;
  szuka_wifi_od = esphome::millis() | 1;
  esphome::wifi::global_wifi_component->set_keep_scan_results(true);  // bez tego zostają tylko znane sieci
  if (!wifi_zegar) wifi_zegar = lv_timer_create(wifi_tik, 50, nullptr);
}
inline void buduj_wifi(lv_obj_t *l) {
  // v0.63: klawisze u góry, sieci pod nimi
  static const Przycisk P[] = {{"Wpisz nazwe", A_SIEC_NAZWA, 0}, {"Polacz WPS", A_WPS, 0}, {"Zasieg 7 dni", A_SIECWYK, 0}};
  u_menu(l, P, 3, 30, &lv_font_montserrat_12);
  lv_obj_t *r = u_rzad(l, 30);
  lv_obj_set_size(u_przycisk(r, monitor.trwa() ? "Monitor dziala - pokaz" : "Monitoruj sieci", akcja_cb, LV_EVENT_CLICKED, A_MONITOR, monitor.trwa() ? 0x1E88E5 : 0, &lv_font_montserrat_12), 149, 30);
  lv_obj_set_size(u_przycisk(r, "Monitor: zapisane", akcja_cb, LV_EVENT_CLICKED, A_MONPLIKI, 0, &lv_font_montserrat_12), 149, 30);
  if (szuka_wifi_od) {  // duży napis i pasek tylko w trakcie szukania
    kui.a[1] = u_napis(l, "", &lv_font_montserrat_20, 0xFFD166);
    kui.bar = u_pasek(l, 14);
  }
  kui.a[0] = u_opis(l, "", 0xC8D0D8);
  for (int i = 0; i < wifi_ile; i++) {
    const SiecWidoczna &w = wifi_lista[i];
    const bool ta = kui.ssid == w.ssid, wl = uklad.zapisana(w.ssid);
    std::string o = ta ? TL("polaczono") : wl ? w.rssi == -127 ? TL("zapisana, nie widac (przytrzymaj: usun)") : TL("zapisana (przytrzymaj: usun)") : wifi_zapisana(w.ssid) ? TL("zapisana w programie") : w.haslo ? TL("nowa, z haslem") : TL("nowa, bez hasla");
    o += w.rssi == -127 ? "" : w.rssi > -60 ? TL(", zasieg dobry") : w.rssi > -75 ? TL(", zasieg sredni") : TL(", zasieg slaby");
    lv_obj_t *k = u_kafel_opis(l, 304, 36, pogoda::bez_ogonkow(w.ssid), o, A_SIEC0 + i, ta);
    lv_obj_remove_event_cb(k, akcja_cb);
    lv_obj_add_event_cb(k, akcja_cb, LV_EVENT_SHORT_CLICKED, (void *) (intptr_t) (A_SIEC0 + i));
    if (wl) lv_obj_add_event_cb(k, akcja_cb, LV_EVENT_LONG_PRESSED, (void *) (intptr_t) (A_SIEC_USUN0 + i));
  }
}
inline void odswiez_wifi() {
  if (kui.otwarty != E_WIFI) return;
  if (szuka_wifi_od && kui.a[1]) {
    u_txt(kui.a[1], esphome::str_sprintf(TL("Szukam... znaleziono: %d"), wifi_widac));
    u_bar(kui.bar, wifi_postep(), 0x1E88E5);
  }
  u_txt(kui.a[0], TL("Teraz: ") + (monitor.trwa() ? std::string(TL("monitor sieci, bez polaczenia")) : kui.ssid.empty() ? std::string(monitor.wraca() ? TL("wracam do sieci...") : TL("brak polaczenia")) : pogoda::bez_ogonkow(kui.ssid)) +
                      (szuka_wifi_od ? std::string() : esphome::str_sprintf(".  Widac sieci: %d", wifi_widac)));
}

// v0.61: monitor sieci (monitor_sieci.h); najnowsze na górze
constexpr int MON_WIERSZY = 16;  // na stronie, w dwóch kolumnach
inline int mon_strona = 0;
inline void mon_nawigacja(lv_obj_t *l, bool czas) {  // strony; czas = od najnowszych
  const lv_font_t *F12 = &lv_font_montserrat_12;
  lv_obj_t *r = u_rzad(l, 28);
  lv_obj_set_size(u_przycisk(r, czas ? LV_SYMBOL_LEFT " Nowsze" : LV_SYMBOL_LEFT, akcja_cb, LV_EVENT_CLICKED, A_MONITOR_NOWSZE, 0, F12), 98, 28);
  kui.a[1] = u_napis(r, "", F12, 0xC8D0D8);
  lv_obj_set_width(kui.a[1], 90);
  lv_obj_set_style_text_align(kui.a[1], LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_size(u_przycisk(r, czas ? "Starsze " LV_SYMBOL_RIGHT : LV_SYMBOL_RIGHT, akcja_cb, LV_EVENT_CLICKED, A_MONITOR_STARSZE, 0, F12), 98, 28);
}
inline int mon_stron(int n, int na_stronie) {
  const int stron = std::max(1, (n + na_stronie - 1) / na_stronie);
  mon_strona = std::min(std::max(0, mon_strona), stron - 1);
  u_txt(kui.a[1], std::to_string(mon_strona + 1) + " / " + std::to_string(stron));
  return stron;
}
inline void mon_wiersze(lv_obj_t *l) {
  lv_obj_t *w = u_pole(l, &st_pusty);
  lv_obj_set_size(w, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(w, LV_FLEX_FLOW_ROW_WRAP);
  lv_obj_set_style_pad_row(w, 4, 0);
  lv_obj_set_style_pad_column(w, 4, 0);
  lv_obj_remove_flag(w, LV_OBJ_FLAG_CLICKABLE);
  for (int i = 0; i < MON_WIERSZY; i++) {
    lv_obj_t *r = u_pole(w, &st_wiersz);
    lv_obj_set_size(r, 148, 36);
    lv_obj_add_event_cb(r, akcja_cb, LV_EVENT_CLICKED, (void *) (intptr_t) (A_MONSIEC0 + i));  // czas i reszta po stuknięciu
    lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
    kui.wart[i] = u_napis_xy(r, 0, 2, "", &lv_font_montserrat_14, 0xFFFFFF);
    kui.wart[MON_WIERSZY + i] = u_napis_xy(r, 0, 19, "", &lv_font_montserrat_12, 0xC8D0D8);
    for (int k = 0; k < 2; k++) {
      lv_obj_set_width(kui.wart[k * MON_WIERSZY + i], lv_pct(100));
      lv_label_set_long_mode(kui.wart[k * MON_WIERSZY + i], LV_LABEL_LONG_CLIP);
    }
  }
}
inline uint32_t mon_kolor(int rssi) { return rssi >= -67 ? 0x60C060 : rssi >= -75 ? 0xFFD166 : 0xFF7A59; }
inline void buduj_monitor(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  mon_strona = 0;
  lv_obj_t *r = u_rzad(l, 30);
  lv_obj_t *b = u_przycisk(r, LV_SYMBOL_SAVE " Przerwij i zapisz", akcja_cb, LV_EVENT_SHORT_CLICKED, A_MONITOR_STOP, 0xB23A3A, F12);
  lv_obj_set_size(b, 200, 30);
  lv_obj_add_event_cb(b, akcja_cb, LV_EVENT_LONG_PRESSED, (void *) (intptr_t) A_MONITOR_WYJDZ);
  lv_obj_set_size(u_przycisk(r, "Zapisane", akcja_cb, LV_EVENT_CLICKED, A_MONPLIKI, 0, F12), 98, 30);
  mon_nawigacja(l, true);
  kui.a[0] = u_opis(l, "", 0xE0E6EC);
  mon_wiersze(l);
  u_opis(l, "Modul jest teraz bez Wi-Fi i tylko slucha. Zapis na karte takze sam, co 5 minut. Przytrzymanie czerwonego przycisku: koniec bez zapisu tego, co przybylo.");
}
// v0.63: zapisane monitorowania - lista plików z karty, po stuknięciu sieci z wybranego pliku (najsilniejsze na górze)
constexpr int MON_PLIKOW = 4, MON_PLIKOW_MAKS = 60;
inline std::string mon_plik;  // pusty = lista plików
inline std::vector<std::string> mon_lista;
inline void mon_zbierz() {
  mon_lista.clear();
  DIR *d = pogoda::sd.zamontuj() ? opendir(MonitorSieci::katalog_sd().c_str()) : nullptr;
  if (!d) return;
  while (dirent *e = readdir(d)) {
    const std::string n = e->d_name;
    if (n.size() < 11 || n.compare(0, 6, "sieci-") || n.compare(n.size() - 4, 4, ".csv")) continue;
    if (monitor.trwa() && monitor.plik.size() > n.size() && monitor.plik.compare(monitor.plik.size() - n.size(), n.size(), n) == 0) continue;  // właśnie pisany
    mon_lista.push_back(n);
    if (mon_lista.size() > MON_PLIKOW_MAKS) mon_lista.erase(std::min_element(mon_lista.begin(), mon_lista.end()));
  }
  closedir(d);
  std::sort(mon_lista.begin(), mon_lista.end(), std::greater<std::string>());
}
inline MonPlik &mon_otwarty() {
  static MonPlik p;
  return p;
}
// "2026-12-26 07:40:12" -> "26.12 07:40"; bez zegara jest "+0:03:12"
inline std::string mon_kiedy(const std::string &t, bool dzien) {
  return t.size() < 16 ? t : (dzien ? t.substr(8, 2) + "." + t.substr(5, 2) + " " : std::string()) + t.substr(11, 5);
}
inline std::string mon_opis(int rssi, int kanal, const char *zabezp) { return esphome::str_sprintf("%d  k.%d  ", rssi, kanal) + TL(zabezp); }
inline void buduj_monpliki(lv_obj_t *l) {
  MonPlik &plik = mon_otwarty();
  mon_nawigacja(l, mon_plik.empty());
  if (mon_plik.empty()) {
    mon_zbierz();
    mon_stron(mon_lista.size(), MON_PLIKOW);
    if (mon_lista.empty()) u_opis(l, pogoda::sd.ok() ? "Nie ma jeszcze zapisanych monitorowan. Siec Wi-Fi -> Monitoruj sieci." : "Brak karty SD");
    for (int i = 0; i < MON_PLIKOW && mon_strona * MON_PLIKOW + i < (int) mon_lista.size(); i++) {
      const std::string &n = mon_lista[mon_strona * MON_PLIKOW + i];
      const bool ok = plik.otworz(MonitorSieci::katalog_sd() + "/" + n, false);
      u_przycisk_kolor(u_kafel_opis(l, 304, 36, MonPlik::data(n), ok ? esphome::str_sprintf("sieci: %d, bez hasla: %d", plik.razem, plik.bez_hasla) : std::string(TL("Nie udalo sie odczytac")), A_MONPLIK0 + i, false), 0x37474F);
    }
    return;
  }
  const bool ok = plik.otworz(MonitorSieci::katalog_sd() + "/" + mon_plik);
  mon_stron(plik.ile(), MON_WIERSZY);
  u_opis(l, ok ? (MonPlik::data(mon_plik) + "   " + esphome::str_sprintf("sieci: %d, bez hasla: %d", plik.razem, plik.bez_hasla)).c_str() : "Nie udalo sie odczytac", 0xE0E6EC);
  mon_wiersze(l);
  for (int i = 0; i < MON_WIERSZY; i++) {
    MonPlik::Zapis z;
    if (!plik.czytaj(mon_strona * MON_WIERSZY + i, &z, 1)) break;
    lv_obj_remove_flag(lv_obj_get_parent(kui.wart[i]), LV_OBJ_FLAG_HIDDEN);
    u_txt(kui.wart[i], z.nazwa == "(ukryta)" ? std::string(TL("(ukryta)")) : pogoda::bez_ogonkow(z.nazwa));
    u_kolor(kui.wart[i], mon_kolor(z.naj));
    u_txt(kui.wart[MON_WIERSZY + i], mon_opis(z.naj, z.kanal, z.zabezp.c_str()));
  }
}
inline int mon_kolejnosc(uint8_t *k) {  // najnowsze pierwsze
  const int n = monitor.ile;
  for (int i = 0; i < n; i++) k[i] = i;
  std::stable_sort(k, k + n, [](uint8_t a, uint8_t b) { return monitor.s[a].od > monitor.s[b].od; });
  return n;
}
inline std::string mon_szczegoly(int i) {  // stuknięta sieć, w monitorze albo w zapisanym pliku
  const int nr = mon_strona * MON_WIERSZY + i;
  std::string nazwa, reszta, czas;
  if (kui.otwarty == E_MONPLIKI) {
    MonPlik::Zapis z;
    if (mon_plik.empty() || !mon_otwarty().czytaj(nr, &z, 1)) return "";
    nazwa = z.nazwa, reszta = mon_opis(z.naj, z.kanal, z.zabezp.c_str()), czas = mon_kiedy(z.od, true) + " - " + mon_kiedy(z.ost, false);
  } else {
    uint8_t k[MonitorLogika::MAKS];
    if (!monitor.trwa() || nr >= mon_kolejnosc(k)) return "";
    const MonSiec &x = monitor.s[k[nr]];
    nazwa = x.o.ssid, reszta = mon_opis(x.o.rssi, x.o.kanal, mon_zabezp(x.o.auth)), czas = mon_czas(x.od, "%d.%m %H:%M") + " - " + mon_czas(x.ost, "%H:%M");
  }
  return (nazwa.empty() || nazwa == "(ukryta)" ? std::string(TL("(ukryta)")) : pogoda::bez_ogonkow(nazwa)) + "\n" + reszta + "\n" + TL("Widac: ") + czas;
}
inline void odswiez_monitor() {
  if (kui.otwarty != E_MONITOR || !kui.a[0]) return;
  if (!monitor.trwa()) return u_txt(kui.a[0], TL("Monitor zatrzymany"));
  std::string t = esphome::str_sprintf(TL("Od %s   znaleziono: %d, bez hasla: %d"), mon_czas(monitor.start_t, "%d.%m %H:%M").c_str(), monitor.razem, monitor.bez_hasla());
  if (!pogoda::sd.ok()) t += TL("\nBrak karty SD, wloz ja przed zapisem");
  else t += monitor.pominiete ? TL("\nLista pelna") : TL("\nWi-Fi wylaczone, wroci po zakonczeniu");
  u_txt(kui.a[0], t);
  uint8_t k[MonitorLogika::MAKS];
  const int n = mon_kolejnosc(k);
  mon_stron(n, MON_WIERSZY);
  const uint32_t teraz = (uint32_t) ::time(nullptr);
  for (int i = 0; i < MON_WIERSZY; i++) {
    lv_obj_t *r = lv_obj_get_parent(kui.wart[i]);
    const int nr = mon_strona * MON_WIERSZY + i;
    if (nr >= n) {
      lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
      continue;
    }
    lv_obj_remove_flag(r, LV_OBJ_FLAG_HIDDEN);
    const MonSiec &x = monitor.s[k[nr]];
    const bool widac = teraz - x.ost < 30;
    u_txt(kui.wart[i], x.o.ssid[0] ? pogoda::bez_ogonkow(x.o.ssid) : std::string(TL("(ukryta)")));
    u_kolor(kui.wart[i], !widac ? 0x8A949E : mon_kolor(x.o.rssi));
    u_txt(kui.wart[MON_WIERSZY + i], mon_opis(x.o.rssi, x.o.kanal, mon_zabezp(x.o.auth)));
  }
}

// ---------------------------------------------------------------------
//  Pogoda z internetu i wybór miasta
// ---------------------------------------------------------------------
inline void buduj_pogode(lv_obj_t *l) {
  lv_obj_t *r = u_rzad(l, 42, &st_karta);
  kui.a[0] = u_napis(r, "", &pogoda::cyfry_28, 0xFFFFFF);
  kui.a[1] = u_napis(r, "", &lv_font_montserrat_12, 0xC8D0D8);
  for (int i = 0; i < 3; i++) {
    r = u_rzad(l, 27, &st_wiersz);
    for (int j = 0; j < 3; j++) {
      kui.wart[i * 3 + j] = u_napis(r, "", j == 1 ? &lv_font_montserrat_16 : &lv_font_montserrat_12, j == 1 ? 0xFFFFFF : 0xC8D0D8);
      lv_obj_set_width(kui.wart[i * 3 + j], j == 0 ? 92 : j == 1 ? 84 : 108);
    }
  }
  lv_obj_set_height(u_przycisk_szer(l, "Zmien miasto", LV_EVENT_CLICKED, A_MIASTO), 28);
  u_opis(l, "Dane: Open-Meteo.com, co 30 minut");
}
inline void odswiez_pogode() {
  const PogodaNet &p = internet.p;
  const bool ok = internet.jest();
  u_txt(kui.a[0], ok ? stopnie(p.teraz) : std::string("--"));
  u_txt(kui.a[1], std::string(uklad.u.miasto) + (ok ? std::string("\n") + pogoda_opis(p.kod) + esphome::str_sprintf(", wiatr %.0f km/h", p.wiatr) : std::string(TL("\nczekam na dane..."))));
  for (int i = 0; ok && i < 3; i++) {
    Karta k;
    karta_pogody(k, i + 1);
    u_txt(kui.wart[i * 3], k.n);
    u_txt(kui.wart[i * 3 + 1], k.w);
    u_txt(kui.wart[i * 3 + 2], k.o);
  }
}
inline void buduj_miasta(lv_obj_t *l) {
  kui.a[0] = u_opis(l, "", 0xC8D0D8);
  for (int i = 0; i < internet.ile; i++)
    u_kafel_opis(l, 304, 34, internet.wyniki[i].nazwa, internet.wyniki[i].region, A_MIASTO0 + i, false);
}
inline void odswiez_miasta() {
  u_txt(kui.a[0], internet.szuka ? TL("Szukam...") : internet.blad ? TL("Brak odpowiedzi - sprawdz internet") : internet.ile ? TL("Wybierz miasto:") : TL("Nie znaleziono. Wroc i wpisz inaczej."));
}

inline void buduj_wps(lv_obj_t *l) {
  kui.a[0] = u_napis(l, "", &lv_font_montserrat_20, 0xFFD166);
  kui.a[1] = u_opis(l, "", 0xE0E6EC);
  u_opis(l, "Nacisnij przycisk WPS w routerze. Na czas laczenia modul znika z sieci; gdy sie nie uda, sam wroci do "
            "dotychczasowej. WPS musi byc wlaczony w routerze i nie dziala w sieci tylko WPA3.");
  u_przycisk_szer(l, "Przerwij", LV_EVENT_CLICKED, A_WPS_STOP);
}
inline void odswiez_wps() {
  if (!kui.a[0]) return;
  static const char *const T[5] = {"", "Przygotowuje radio...", "Nacisnij WPS w routerze", "Polaczono, restart...", "Nie udalo sie"};
  u_txt(kui.a[0], T[wps.stan()]);
  u_txt(kui.a[1], wps.trwa() ? esphome::str_sprintf("Zostalo %d s", wps.zostalo())
                  : wps.stan() == Wps::UDANE ? TL("Siec: ") + pogoda::bez_ogonkow(wps.ssid) : std::string(TL("Wracam do dotychczasowej sieci.")));
}

// ---------------------------------------------------------------------
//  Podłączenia: co jest na każdym złączu i co można tam podłączyć
// ---------------------------------------------------------------------
inline void buduj_podlaczenia(lv_obj_t *l) {
  const std::string gl = "IO" + std::to_string(kui.io_glosnik);
  const std::string P[5] = {pogoda::io1_txt, "IO27", "IO16 IO17", gl, TL("Karta SD")};
  for (int i = 0; i < 5; i++) {
    lv_obj_t *r = u_rzad(l, 29, &st_wiersz);
    lv_obj_set_width(u_napis(r, P[i].c_str(), &lv_font_montserrat_12, 0xFFD166), 66);
    kui.wart[i] = u_napis(r, "", &lv_font_montserrat_12, 0xC8D0D8);
    lv_obj_set_width(kui.wart[i], 10);
    lv_obj_set_flex_grow(kui.wart[i], 1);
    lv_label_set_long_mode(kui.wart[i], LV_LABEL_LONG_CLIP);
    lv_obj_set_style_text_line_space(kui.wart[i], -2, 0);
  }
  static const Przycisk B[2] = {{"Czujniki", A_CZUJNIKI, 0}, {"Magistrala", A_MAG, 0}};
  u_menu(l, B, 2, 26, &lv_font_montserrat_12);
}
inline std::string stopnie_bat() { return bateria.jest() ? esphome::str_sprintf("%.2f V, ", bateria.v) + bateria_proc_txt() : std::string(TL("nie odpowiada")); }
#ifdef Z_BME
inline bool lcd_tu(int io, std::string &t);  // urz_ekran.h
#endif
inline void odswiez_podlaczenia() {
  for (int p = 0; p < 2; p++) {
    std::string t;
    const auto tr = pogoda::czujniki.tryb(p);
    if (pogoda::czujniki.gps(p)) {
      u_txt(kui.wart[p], "GPS");
      u_kolor(kui.wart[p], 0x9BE38F);
      continue;
    }
    #ifdef Z_BME
    if (!bme.na_pinie(pogoda::czujniki.io(p)) && !ruch.na_pinie(pogoda::czujniki.io(p)) && lcd_tu(pogoda::czujniki.io(p), t)) {
      u_txt(kui.wart[p], t);
      u_kolor(kui.wart[p], 0x9BE38F);
      continue;
    }
    if (!bme.na_pinie(pogoda::czujniki.io(p)) && ruch.na_pinie(pogoda::czujniki.io(p)) && !(bateria.miernik() && (bateria.sda == pogoda::czujniki.io(p) || bateria.scl == pogoda::czujniki.io(p)))) {
      u_txt(kui.wart[p], std::string(ruch.kompas() ? ruch.uklad() : "MPU6050") + (pogoda::czujniki.io(p) == ruch.sda() ? " (SDA)" : " (SCL)"));
      u_kolor(kui.wart[p], 0x9BE38F);
      continue;
    }
    if (bme.na_pinie(pogoda::czujniki.io(p)) && !(bateria.miernik() && (bateria.sda == pogoda::czujniki.io(p) || bateria.scl == pogoda::czujniki.io(p)))) {
      u_txt(kui.wart[p], esphome::str_sprintf("%s (%s)", bme.uklad(), pogoda::czujniki.io(p) == bme.sda() ? "SDA" : "SCL") + (bme.jest() ? esphome::str_sprintf("\n%.1f hPa", bme.o.hpa) : std::string("")));
      u_kolor(kui.wart[p], 0x9BE38F);
      continue;
    }
    #endif
    #ifdef Z_LICZNIK
    if (const int nr = lic_we.na_pinie(pogoda::czujniki.io(p)); nr >= 0) {
      u_txt(kui.wart[p], TL("licznik") + (": " + lic_nazwa(nr)));
      u_kolor(kui.wart[p], 0x9BE38F);
      continue;
    }
    #endif
    if (pogoda::czujniki.zajety(p)) {
      u_txt(kui.wart[p], std::string(TL("bateria: ")) + bateria.uklad() + TL(" (razem z IO23)\n") + stopnie_bat());
      u_kolor(kui.wart[p], 0x9BE38F);
      continue;
    }
    if (tr == pogoda::PIN_DHT) {
      t = "DHT22 " + std::string(pogoda::NAZWY[p]) + ": " + stopnie(kui.wt[p]) + TL("\nzlacze zajete");
    } else if (tr == pogoda::PIN_DS) {
      int n = 0;
      std::string o;
      for (int i = 0; i < 4; i++)
        if (pogoda::czujniki.ds_wykryty(i) && pogoda::czujniki.ds_pin(i) == p) n++, o += " " + stopnie(kui.wt[pogoda::DS_PIERWSZY + i]);
      t = esphome::str_sprintf("DS18B20 x%d:", n) + o + (n < 4 ? TL("\nmozna dolozyc kolejne na tym samym zlaczu") : TL("\nkomplet"));
    } else {
      t = TL("wolne\npodlacz: DHT22 albo do 4 x DS18B20");
    }
    u_txt(kui.wart[p], t);
    u_kolor(kui.wart[p], tr == pogoda::PIN_SZUKAM ? 0xC8D0D8 : 0x9BE38F);
  }
  std::string t;
  if (!magistrala_wlasna()) {
    t = TL("nieuzywane w tej funkcji\ndla Kotla i Rekuperacji");
  } else if (!wejscia.adres) {
    t = TL("ekspander PCF8575: brak odpowiedzi\npodlacz: SDA do IO16, SCL do IO17");
  } else if (sync_modul.rola == M_KOCIOL) {
    auto we = [](int r) {
      const int x = wejscia.wejscie[r];
      return x < 16 ? esphome::str_sprintf("P%d%d", x / 8, x % 8) : x == WEJ_BRAK ? std::string("-") : x == WEJ_IO35 ? std::string("IO35") : std::string(TL("wprost"));
    };
    t = esphome::str_sprintf("PCF8575 0x%02X, podajnik ", (unsigned) wejscia.adres) + we(R_PODAJNIK) + TL("\npompa ") + we(R_POMPA) + TL(", zasilanie ") + we(R_ZASILANIE);
  } else {
    t = esphome::str_sprintf("PCF8575 0x%02X\nP00-P02 biegi, P03 zasilanie", (unsigned) wejscia.adres);
  }
  u_txt(kui.wart[2], t);
  u_kolor(kui.wart[2], magistrala_wlasna() && wejscia.adres ? 0x9BE38F : 0xC8D0D8);
  u_txt(kui.wart[3], kui.io_glosnik == 26 ? TL("glosnik na zlaczu SPEAK\nmodul nie wie, czy jest podlaczony") : TL("glosnika nie ma\nzlacze SPEAK zajmuje czujnik"));
  u_txt(kui.wart[4], pogoda::sd.ok() ? esphome::str_sprintf("jest, wolne %u MB\nzapis pomiarow i Dziennika", (unsigned) pogoda::sd.wolne_mb()) : std::string(TL("brak karty\nmicroSD, format FAT32")));
  u_kolor(kui.wart[4], pogoda::sd.ok() ? 0x9BE38F : 0xC8D0D8);
}

// ---------------------------------------------------------------------
//  Bateria: wszystkie pomiary, napięcie z 24 h, liczniki i ustawienia
// ---------------------------------------------------------------------
inline bool wyk_cis() {
  #ifdef Z_BME
  return kui.otwarty == E_CISWYK;
  #else
  return false;
  #endif
}
inline void bat_widok() {
  #ifdef Z_BME
  if (wyk_cis()) return wyk_widok.wczytaj(bme.w, kui.bat_okres, 0);
  #endif
  if (kui.otwarty == E_SIECWYK) wyk_widok.wczytaj(zasieg.w, kui.bat_okres, ZAS_ROZL);
  else wyk_widok.wczytaj(bateria.wykres, kui.bat_okres, 0);
  if (pogoda::pokaz && wyk_widok.przyklad(kui.otwarty == E_SIECWYK, kui.bat_okres)) pogoda::pokaz_przyklad = true;
}
// punkt wykresu: % albo V baterii, na ekranie sieci dBm; NAN = brak
inline float bat_punkt(int i) {
  if (kui.otwarty == E_SIECWYK) return Zasieg::dbm(wyk_widok.b[i]);
  if (wyk_cis()) return wyk_widok.b[i] ? wyk_widok.a[i] / 10.0f : NAN;
  const int x = kui.bat_volty ? wyk_widok.a[i] : wyk_widok.b[i];
  return !x ? NAN : kui.bat_volty ? x / 1000.0f : x - 1;
}
inline uint32_t bat_kolor_punktu(int i) {
  if (wyk_cis()) return 0xC8A2FF;
  if (kui.otwarty == E_SIECWYK) return bat_punkt(i) >= -67 ? 0x60C060 : bat_punkt(i) >= -75 ? 0xFFD166 : 0xFF7A59;
  return bateria_kolor_proc(wyk_widok.b[i] ? wyk_widok.b[i] - 1 : NAN);
}
// jedna linia pod wykresem: zakres z wybranego okresu
inline void bat_podpis() {
  if ((kui.otwarty != E_BATWYKRES && kui.otwarty != E_SIECWYK && !wyk_cis()) || !kui.a[0]) return;
  const bool siec = kui.otwarty == E_SIECWYK;
  if (!siec && !wyk_cis() && !bateria.jest() && !pogoda::pokaz) return u_txt(kui.a[0], TL("miernik nie odpowiada"));
  float lo = 1e9f, hi = siec ? -1e9f : -1;
  bat_widok();
  for (int i = 0; i < wyk_widok.ile; i++) {
    const float w = bat_punkt(i);
    if (std::isnan(w)) continue;
    lo = std::min(lo, w);
    hi = std::max(hi, w);
  }
  #ifdef Z_BME
  if (wyk_cis()) {
    std::string s = bme.jest() ? esphome::str_sprintf("%.1f hPa  ", bme.o.hpa) + cis_zmiana() : std::string("--");
    if (hi >= 0) s += esphome::str_sprintf("    min %.0f  max %.0f", lo, hi);
    u_txt(kui.a[0], s);
    return duzy.odswiez();
  }
  #endif
  if (siec) {
    u_txt(kui.a[0], hi > -200 && lo < 0 ? esphome::str_sprintf("najslabszy %.0f, najlepszy %.0f dBm", lo, hi) : std::string(TL("Zasieg Wi-Fi: pierwszy punkt za chwile")));
    return duzy.odswiez();
  }
  std::string s = bateria.jest() ? bateria_proc_txt() + esphome::str_sprintf("  %.2f V", bateria.v) : std::string();
  if (hi >= 0) s += esphome::str_sprintf(kui.bat_volty ? "     najmniej %.2f V, najwiecej %.2f V" : "     najmniej %.0f%%, najwiecej %.0f%%", lo, hi);
  u_txt(kui.a[0], s);
  duzy.odswiez();
}
inline void bat_przyciski() {
  for (int i = 0; i < 5; i++)
    if (kui.okres[i]) lv_obj_set_style_bg_color(kui.okres[i], barwa((i < 4 ? i == kui.bat_okres : kui.bat_volty) ? 0x1E88E5 : 0x37474F), 0);
}
inline void bat_okres_cb(lv_event_t *e) {
  if (dane(e) == 4) kui.bat_volty = !kui.bat_volty;
  else kui.bat_okres = dane(e);
  bat_przyciski();
  bat_podpis();
  if (kui.wykres) lv_obj_invalidate(kui.wykres);
}
inline void bat_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const bool siec = kui.otwarty == E_SIECWYK, cis = wyk_cis(), volty = !siec && !cis && kui.bat_volty;
  const int x0 = a.x1 + 34, x1 = a.x2 - 6, y0 = a.y1 + 10, y1 = a.y2 - 20;
  bat_widok();
  const int ile = wyk_widok.ile;
  float lo = siec ? -100 : 0, hi = siec ? -20 : 100;
  if (volty || cis) {
    lo = 1e9f, hi = 0;
    for (int i = 0; i < ile; i++)
      if (const float v = bat_punkt(i); !std::isnan(v)) lo = std::min(lo, v), hi = std::max(hi, v);
    if (hi <= 0) lo = cis ? 1000 : 3, hi = cis ? 1000 : 4.2f;
    if (cis) {  // pełne hPa, co najmniej 8 na całą wysokość
      const int r = std::max(8, ((int) ceilf(hi) - (int) floorf(lo) + 3) / 4 * 4);
      lo = lroundf((lo + hi - r) / 2);
      hi = lo + r;
    } else {
      lo -= 0.02f;
      hi += 0.02f;
    }
  }
  // linie poziome
  const int linii = 4;
  for (int i = 0; i <= linii; i++) {
    const int y = y1 - (y1 - y0) * i / linii;
    wyk_prost(l, x0, y, x1, y, i ? 0x2C3642 : 0x56606B);
    const float w = lo + (hi - lo) * i / linii;
    wyk_napis(l, a.x1, y - 7, 30, LV_TEXT_ALIGN_RIGHT, esphome::str_sprintf(volty ? "%.2f" : siec || cis ? "%.0f" : "%.0f%%", w).c_str(), 0x8A949E);
  }
  const float sx = (float) (x1 - x0) / std::max(1, ile - 1), sy = (y1 - y0) / (hi - lo);
  if (koc.czas_ok) {  // godziny co 6 h (24 h), przy 3 i 7 dniach granice dni, przy 30 poniedziałki
    static const char *const DN[7] = {"nd", "pn", "wt", "sr", "cz", "pt", "sb"};
    int ost = -1;
    for (int i = 0; i < ile; i++) {
      const time_t c = koc.teraz - (time_t) (ile - 1 - i) * wyk_widok.krok * 600;
      struct tm t;
      localtime_r(&c, &t);
      const int nr = kui.bat_okres ? t.tm_mday : t.tm_hour / 6;
      if (ost >= 0 && nr != ost && (kui.bat_okres < 3 || t.tm_wday == 1)) {
        const int x = x0 + (int) (i * sx);
        wyk_prost(l, x, y0, x, y1 + 3, 0x2C3642);
        const std::string n = kui.bat_okres ? std::string(TL(DN[t.tm_wday])) + esphome::str_sprintf(" %d", t.tm_mday) : esphome::str_sprintf("%d:00", t.tm_hour);
        wyk_napis(l, std::min(x - 20, (int) a.x2 - 41), y1 + 4, 40, LV_TEXT_ALIGN_CENTER, n.c_str(), 0x8A949E);
      }
      ost = nr;
    }
  }
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.width = 2;
  // punktów bywa więcej niż miejsca na ekranie
  const int krok = siec ? 1 : std::max(1, ile / std::max(1, (int) (x1 - x0)));
  bool byl = false, jakis = false;
  for (int i = ile ? (ile - 1) % krok : 0; i < ile; i += krok) {
    if (siec && wyk_widok.b[i] >> 7) wyk_prost(l, x0 + (int) (i * sx), y1 - 14, x0 + (int) (i * sx) + 1, y1 - 1, 0xFF5050);
    const float v = bat_punkt(i);
    if (std::isnan(v)) {
      byl = false;
      continue;
    }
    jakis = true;
    const uint32_t kolor = bat_kolor_punktu(i);
    d.color = barwa(kolor);
    d.p2.x = x0 + (int) (i * sx);
    d.p2.y = y1 - (int) ((v - lo) * sy);
    if (byl) lv_draw_line(l, &d);
    else wyk_prost(l, d.p2.x - 1, d.p2.y - 1, d.p2.x + 1, d.p2.y + 1, kolor);
    d.p1 = d.p2;
    byl = true;
  }
  if (!jakis) wyk_napis(l, x0, (y0 + y1) / 2 - 7, x1 - x0, LV_TEXT_ALIGN_CENTER, TL("pierwszy punkt za kilka sekund"), 0x8A949E);
}
inline void buduj_baterie(lv_obj_t *l) {  // procent i wykres są gdzie indziej: tu wszystko na jednym ekranie
  const lv_font_t *F12 = &lv_font_montserrat_12;
  if (!bateria.jest() && bateria.adc) {
    u_opis(l, "Brak baterii albo napiecie ponizej 2,5 V.\n\nOgniwo Li-Ion 3,7 V podlacz do zlacza BAT na plytce i otworz ten ekran ponownie.");
    return;
  }
  #ifdef Z_LICZNIK
  if (!bateria.jest() && bateria.miernik()) {
    u_opis(l, "Miernik dziala, ale zaden kanal nie jest ustawiony jako bateria tego modulu.\n\nWyniki sa w Liczniku. Tam tez, w Ustaw, mozna zmienic, co mierzy kanal.");
    u_przycisk_szer(l, "Licznik", LV_EVENT_CLICKED, A_LICZNIKI);
    return;
  }
  #endif
  if (!bateria.jest()) {
    #ifdef POBOR_ZEWN
    u_przycisk_szer(l, "Test poboru, mierzy inny modul", LV_EVENT_CLICKED, A_POBOR, 0, F12);
    #endif
    u_opis(l, esphome::str_sprintf("Miernik baterii nie odpowiada.\n\nINA219 albo INA3221: SDA do IO23, SCL do IO%d, VCC do 3.3V, GND do GND. Bateria przez VIN+ i VIN- "
              "(INA3221: kanal 1). Modul sprawdza tez zamienione SDA i SCL - sam, co 10 sekund.\n\n"
              "Po podlaczeniu otworz ten ekran ponownie.", bateria.pin_scl).c_str());
    return;
  }
  lv_obj_t *r = u_pole(l, &st_karta);
  lv_obj_set_size(r, lv_pct(100), 66);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
  kui.a[2] = u_napis_xy(r, 0, -3, "", F12, 0xE0E6EC);
  kui.a[3] = u_napis_xy(r, 150, -3, "", F12, 0xE0E6EC);
  r = u_rzad(l, 30);
  if (!bateria.adc) lv_obj_set_size(u_przycisk(r, "Historia cykli", akcja_cb, LV_EVENT_CLICKED, A_BATCYKLE, 0, F12), 98, 30);
  lv_obj_set_size(u_przycisk(r, "Ustawienia", akcja_cb, LV_EVENT_CLICKED, A_BATUST, 0, F12), 98, 30);
  lv_obj_set_size(u_przycisk(r, "Zeruj (trzymaj)", akcja_cb, LV_EVENT_LONG_PRESSED, A_BAT_ZERUJ, 0xB23A3A, F12), 98, 30);
  lv_obj_t *k = u_karta(l, "Podsumowanie", 0x8AB4F8);
  kui.a[4] = u_opis(k, "", 0xE0E6EC);
  if (bateria.adc) return;
  k = u_karta(l, "Poznana bateria", 0x8AB4F8);
  kui.a[5] = u_opis(k, "", 0xE0E6EC);
  if (bateria.nauka.poznana() && fabsf(bateria.nauka.z.poj - bateria.u.pojemnosc) >= 1)
    u_przycisk_szer(l, (std::string(TL("Wpisz te pojemnosc: ")) + esphome::str_sprintf("%.0f mAh", bateria.nauka.z.poj)).c_str(), LV_EVENT_CLICKED, A_BAT_WPISZ, 0x2E7D32, F12);
  u_przycisk_szer(l, "Test baterii (1 minuta)", LV_EVENT_CLICKED, A_BAT_TEST, 0, F12);
  kui.a[6] = u_opis(l, "", 0xE0E6EC);
  #ifdef PELNY_POBOR
  u_przycisk_szer(l, "Pelny test poboru (3 minuty)", LV_EVENT_CLICKED, A_POBOR, 0, F12);
  #endif
}
// v0.48: co moduł zmierzył sam (ogniwo.h)
inline std::string bateria_poznana() {
  const auto &o = bateria.nauka;
  std::string t;
  if (o.poznana()) {
    t = esphome::str_sprintf("Pojemnosc %.0f mAh (pomiarow: %u)", o.z.poj, (unsigned) o.z.pomiarow);
    if (bateria.u.pojemnosc) t += esphome::str_sprintf("\nto %.0f%% wpisanej (%u mAh)", o.z.poj * 100 / bateria.u.pojemnosc, (unsigned) bateria.u.pojemnosc);
  } else {
    t = TL("Pojemnosc: jeszcze nieznana. Naladuj do pelna, rozladuj ponizej 40% i znow naladuj.");
  }
  t += o.opor_znany() ? esphome::str_sprintf("\nOpor ogniwa z przewodami %.2f oma", o.opor()) : std::string(TL("\nOpor ogniwa: jeszcze mierze"));
  if (o.z.lad_ma > 0) t += esphome::str_sprintf("\nLadowarka: %.0f mA, %.2f V, %.1f W", o.z.lad_ma, o.z.lad_v, o.z.lad_ma * o.z.lad_v / 1000);
  return t;
}
inline std::string bateria_test_txt() {
  if (bateria.test.trwa())
    return std::string(TL("Mierze: ")) + TL(BAT_TEST_TXT[bateria.test.etap]) + esphome::str_sprintf(", %d s", bateria.test.zostalo_s(esphome::millis()));
  const auto &z = bateria.nauka.z;
  if (!z.test_czas) return TL("Test mierzy pobor pradu: z ekranem, bez ekranu i bez Wi-Fi. Ekran na chwile zgasnie.");
  std::string t = std::string(TL("Test ")) + koc_data(z.test_czas) + TL(", czas na pelnej baterii:");
  for (int k = 0; k < (SEN_UMIE ? BAT_TESTOW : 3); k++)
    if (z.test_ma[k] > 0) t += std::string("\n") + TL(BAT_TEST_TXT[k]) + esphome::str_sprintf(": %.0f mA, ", z.test_ma[k]) + bateria_czas((int) (bateria.pojemnosc() / z.test_ma[k] * 60));
  if (bat_pobor.n[3] && bat_pobor.ma[3] > 0.5f) t += esphome::str_sprintf("\nsen: %.1f mA, ", bat_pobor.ma[3]) + bateria_czas((int) (bateria.pojemnosc() / bat_pobor.ma[3] * 60));
  return t;
}
#ifdef PELNY_POBOR
inline std::string pobor_txt() {
  if (pobor.trwa())
    return std::string(TL("Mierze: ")) + TL(POBOR_TXT[pobor.etap]) + esphome::str_sprintf(", %d s", pobor.zostalo_s(esphome::millis()));
  return pobor.w.czas ? std::string(TL("Test ")) + koc_data(pobor.w.czas) + "\n\n" + pobor.opis(bateria.pojemnosc(), bateria_czas) : std::string(TL("Testu jeszcze nie bylo."));
}
inline void buduj_pobor(lv_obj_t *l) {
  #ifdef POBOR_ZEWN
  if (!bateria.jest())
    u_opis(l, "Ten modul ma byc zasilany przez miernik INA innego modulu. Tam otworz Licznik, Test i wybierz: z badanego modulu.\n"
              "Kazda czesc jest wlaczona 35 sekund. Od polowy testu modul znika z sieci, na koncu zasnie i sam wstanie: razem ok. 8 minut. Dotkniecie przerywa.");
  else
  #endif
  u_opis(l, "Modul po kolei wylacza i wlacza swoje czesci i mierzy prad z baterii. Ekran zgasnie, dioda zaswieci, glosnik cicho zagra. "
            "Na koncu modul zasnie na 20 sekund i sam wstanie. Bez ladowarki, dotkniecie przerywa.");
  u_przycisk_szer(l, "Zacznij test", LV_EVENT_CLICKED, A_POBOR_START, 0x2E7D32);
  kui.a[0] = u_opis(l, pobor_txt().c_str(), 0xE0E6EC);
}
#endif
// ostatnie ładowanie, ostatnia praca z baterii i średnie z zapisanych cykli
inline std::string bateria_podsumowanie() {
  std::string t;
  for (int tryb = 2; tryb >= 1; tryb--) {
    int n = 0;
    float mah = 0, sek = 0, ma = 0;
    const Bateria::Cykl *ost = nullptr;
    for (int i = 0; i < bateria.ile_cykli(); i++) {
      const Bateria::Cykl &c = bateria.cykl(i);
      if (c.tryb != tryb) continue;
      if (!ost) ost = &c;
      n++;
      mah += c.mah;
      sek += c.sek;
      ma += c.sr_i;
    }
    if (!ost) continue;
    if (!t.empty()) t += "\n";
    t += std::string(tryb == 2 ? TL("Ostatnio z baterii: ") : TL("Ostatnie ladowanie: ")) + bateria_czas(ost->sek / 60) + esphome::str_sprintf(", %.0f mAh", ost->mah);
    if (n > 1) t += esphome::str_sprintf("\n  srednio z %d: ", n) + bateria_czas((int) (sek / n / 60)) + esphome::str_sprintf(", %.0f mAh, %.0f mA", mah / n, ma / n);
  }
  return t.empty() ? std::string(TL("Jeszcze zadnego pelnego cyklu. Pojawi sie po podlaczeniu albo odlaczeniu ladowarki.")) : t;
}
inline void buduj_batcykle(lv_obj_t *l) {
  for (int i = 0; i < Bateria::CYKLOW; i++) {
    lv_obj_t *k = u_karta(l, "", 0x8AB4F8);
    kui.wart[10 + i] = lv_obj_get_child(k, 0);
    kui.wart[i] = u_opis(k, "");
  }
}
inline void odswiez_batcykle() {
  for (int i = 0; i < Bateria::CYKLOW; i++) {
    if (i >= bateria.ile_cykli()) {
      u_txt(kui.wart[10 + i], i ? std::string("") : std::string(TL("Brak zapisanych cykli")));
      u_txt(kui.wart[i], i ? std::string("") : std::string(TL("Cykl ladowania albo pracy pojawi sie po zmianie kierunku pradu.")));
      continue;
    }
    const Bateria::Cykl &c = bateria.cykl(i);
    u_txt(kui.wart[10 + i], std::string(c.tryb == 1 ? TL("Ladowanie") : TL("Praca z baterii")) +
                              (c.proc_od && c.proc_do ? esphome::str_sprintf("  %d%% -> %d%%", c.proc_od - 1, c.proc_do - 1) : std::string("")));
    u_kolor(kui.wart[10 + i], c.tryb == 1 ? 0x8FD3FF : 0x60C060);
    u_txt(kui.wart[i], koc_data(c.start) + "\n" + koc_czas_pracy(c.sek) + "  " +
                        esphome::str_sprintf("%.3f Ah", c.mah / 1000.0f) +
                        esphome::str_sprintf("\nPrad: sr %.0f / min %.0f / max %.0f mA", c.sr_i, c.min_i, c.max_i) +
                        esphome::str_sprintf("\nNapiecie: sr %.2f / min %.2f / max %.2f V", c.sr_v, c.min_v, c.max_v) +
                        esphome::str_sprintf("\nMoc: sr %.3f / min %.3f / max %.3f W", c.sr_w, c.min_w, c.max_w));
  }
}
inline void buduj_batwykres(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  if (odsw_rzad()) lv_obj_add_flag(odsw_rzad(), LV_OBJ_FLAG_HIDDEN);  // cały ekran dla wykresu
  lv_obj_t *r = u_rzad(l, 28);
  lv_obj_set_size(u_przycisk(r, LV_SYMBOL_LEFT " Wroc", akcja_cb, LV_EVENT_CLICKED, A_WSTECZ, 0x1E88E5, F12), 62, 28);
  static const char *const T[5] = {"24 h", "3 dni", "7 dni", "30 dni", "Volty"};
  for (int i = 0; i < (kui.otwarty == E_SIECWYK || wyk_cis() ? 4 : 5); i++) {
    kui.okres[i] = u_przycisk(r, T[i], bat_okres_cb, LV_EVENT_CLICKED, i, 0, F12);
    lv_obj_set_size(kui.okres[i], 44, 28);
  }
  bat_przyciski();
  lv_obj_t *w = kui.wykres = u_pole(l, &st_karta);
  lv_obj_set_width(w, lv_pct(100));
  lv_obj_set_flex_grow(w, 1);
  lv_obj_add_event_cb(w, bat_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_flag(w, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(w, duzy_cb, LV_EVENT_CLICKED, nullptr);  // stuknięcie: cały ekran
  kui.a[0] = u_opis(l, "", 0xC8D0D8);
}
inline void odswiez_batwykres() {
  bat_podpis();
  static uint32_t ost = 0;
  uint32_t n = bateria.wykres.zmian + zasieg.w.zmian;
  #ifdef Z_BME
  n += bme.w.zmian;
  #endif
  if (!kui.wykres || n == ost) return;
  ost = n;
  lv_obj_invalidate(kui.wykres);
}
// v0.48: zasięg Wi-Fi z 7 dni i wnioski (trwaly.h)
inline std::string wnioski_txt() {
  static const char *const PORA[4] = {"w nocy", "rano", "po poludniu", "wieczorem"};
  const WnioskiWifi r = zasieg.wnioski();
  if (r.punktow < 2 || std::isnan(r.srednio)) return TL("Zbieram dane: punkt co 10 minut, wnioski po kilku godzinach.");
  std::string t = esphome::str_sprintf("Srednio %.0f dBm: ", r.srednio) + (r.srednio >= -60 ? TL("bardzo dobry") : r.srednio >= -67 ? TL("dobry") : r.srednio >= -75 ? TL("sredni") : TL("slaby"));
  if (r.slaba_pora >= 0) t += std::string(TL("\nNajslabiej ")) + TL(PORA[r.slaba_pora]) + esphome::str_sprintf(": %.0f dBm", r.pora[r.slaba_pora]);
  if (!std::isnan(r.doba) && !std::isnan(r.wczesniej) && fabsf(r.doba - r.wczesniej) >= 5)
    t += esphome::str_sprintf(r.doba < r.wczesniej ? "\nOstatnia doba slabsza o %.0f dB niz wczesniej" : "\nOstatnia doba lepsza o %.0f dB niz wczesniej", fabsf(r.doba - r.wczesniej));
  const float dni = std::max(1.0f, r.punktow / 144.0f);
  t += r.rozlaczen ? esphome::str_sprintf("\nRozlaczenia: %d (czerwone kreski)", r.rozlaczen) : std::string(TL("\nBez rozlaczen"));
  if (r.bez_sieci) t += TL("\nBez sieci: ") + bateria_czas(r.bez_sieci * 10);
  t += "\n\n";
  if (r.punktow < 36) return t + TL("Rada bedzie po 6 godzinach pomiarow.");
  if (r.srednio < -75) return t + TL("Rada: przestaw modul blizej routera albo dodaj wzmacniacz sieci. Nie zaslaniaj anteny metalem.");
  if (r.srednio < -67) return t + (r.rozlaczen > 2 * dni ? TL("Rada: przestaw modul o metr albo obroc go, bo zasieg jest na granicy i zrywa polaczenie.") : TL("Rada: wystarcza, ale na granicy. Pomoze obrocenie modulu albo przestawienie o metr."));
  if (r.rozlaczen > 2 * dni) return t + TL("Rada: zasieg jest dobry, a siec sie zrywa. Sprawdz router (kanal, restart w nocy) i zasilanie modulu.");
  if (r.slaba_pora >= 0) return t + TL("Rada: o tej porze cos zakloca siec (sasiedzi, sprzet). Mozna zmienic kanal w routerze.");
  return t + TL("Rada: nic nie trzeba zmieniac.");
}
inline void buduj_siecwyk(lv_obj_t *l) {
  buduj_batwykres(l);
  lv_obj_set_flex_grow(kui.wykres, 0);
  lv_obj_set_height(kui.wykres, 124);  // stuknięcie rozwija na cały ekran
  kui.a[1] = u_opis(u_karta(l, "Wnioski", 0x8AB4F8), "", 0xE0E6EC);
}
inline void odswiez_siecwyk() {
  odswiez_batwykres();
  static uint32_t ost = 0;  // wnioski czytają 7 dni z pamięci: tylko po otwarciu i po nowym punkcie
  if (!kui.a[1] || (*lv_label_get_text(kui.a[1]) && ost == zasieg.w.zmian)) return;
  ost = zasieg.w.zmian;
  u_txt(kui.a[1], wnioski_txt());
}
// wiersz "nazwa  -  wartość  +"
inline lv_obj_t *u_wiersz_pm(lv_obj_t *l, const char *nazwa, int mniej, int wiecej) {
  lv_obj_t *r = u_rzad(l, 34, &st_wiersz), *w = nullptr;
  lv_obj_t *n = u_napis(r, nazwa, &lv_font_montserrat_12, 0xE0E6EC);
  lv_obj_set_width(n, 10);
  lv_obj_set_flex_grow(n, 1);
  for (int i = 0; i < 2; i++) {
    lv_obj_t *b = u_przycisk(r, i ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, akcja_cb, LV_EVENT_SHORT_CLICKED, i ? wiecej : mniej);
    lv_obj_add_event_cb(b, akcja_cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *) (intptr_t) (i ? wiecej : mniej));
    lv_obj_set_size(b, 36, 28);
    if (i) break;
    w = u_napis(r, "", &lv_font_montserrat_14, 0xFFFFFF);
    lv_obj_set_width(w, 80);
    lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
  }
  return w;
}
inline void buduj_batust(lv_obj_t *l) {
  kui.a[0] = u_wiersz_pm(l, TL("Napiecie wg miernika"), A_BAT_VM, A_BAT_VP);
  kui.a[1] = u_wiersz_pm(l, TL("Pojemnosc baterii"), A_BAT_MNIEJ, A_BAT_WIECEJ);
  static const Przycisk P[3] = {{"Odwroc prad", A_BAT_KIER, 0}, {"Bez poprawki", A_BAT_VZERO, 0}, {"Gotowe", A_BATDET, 0}};
  u_menu(l, P, 3, 30, &lv_font_montserrat_12);
  kui.a[2] = u_opis(l, "", 0xC8D0D8);
  if (!bateria.adc) u_przycisk_szer(l, "Nowa bateria: ucz sie od nowa (trzymaj)", LV_EVENT_LONG_PRESSED, A_BAT_NOWA, 0xB23A3A, &lv_font_montserrat_12);
  u_opis(l, "Zmierz napiecie na zaciskach baterii, kilka minut po odlaczeniu ladowarki, i ustaw tu taka sama wartosc.");
}
inline void odswiez_batust() {
  u_txt(kui.a[0], bateria.jest() ? esphome::str_sprintf("%.2f V", bateria.v) : std::string("--"));
  u_txt(kui.a[1], esphome::str_sprintf("%u mAh", (unsigned) bateria.u.pojemnosc));
  const float p = (bateria.mnoznik() - 1) * 100;
  u_txt(kui.a[2], (fabsf(p) < 0.05f ? std::string(TL("Bez poprawki napiecia")) : esphome::str_sprintf("Poprawka napiecia %+.1f%%", p)) +
                      (bateria.jest() && !bateria.adc ? esphome::str_sprintf("\nPrad %.0f mA: %s", fabsf(bateria.i), fabsf(bateria.i) < 15 ? TL("zasilanie z ladowarki") : bateria.i < 0 ? TL("ladowanie") : TL("praca z baterii")) : std::string("")));
}
inline void odswiez_baterie() {
  if (!kui.a[2] || !bateria.jest()) return;
  if (bateria.adc) {
    u_txt(kui.a[2], esphome::str_sprintf("Napiecie %.2f V\nMin %.2f V\nMax %.2f V", bateria.v, bateria.vmin, bateria.vmax));
    u_txt(kui.a[3], bateria.z_baterii() ? TL("Pracuje z baterii") : bateria.laduje() ? TL("Laduje sie") : TL("Na ladowarce"));
    u_txt(kui.a[4], TL("Ta plytka mierzy tylko napiecie, bez pradu i mAh. Procent i ladowanie sa z niego oszacowane."));
    return;
  }
  const int n = bateria.ogniw();
  u_txt(kui.a[2], esphome::str_sprintf("Napiecie %.3f V\n", bateria.v) + (n > 1 ? esphome::str_sprintf("Ogniwo %.2f V (x%d)\n", bateria.v / n, n) : std::string("")) +
                      esphome::str_sprintf("Prad %.1f mA\nMoc %.3f W", bateria.i, bateria.w) + (n > 1 ? std::string("") : esphome::str_sprintf("\nMin %.2f  max %.2f V", bateria.vmin, bateria.vmax)));
  if (bateria.trzy) {  // trzy kanały zamiast powtórzonych pomiarów baterii; * = bateria
    std::string t;
    for (int k = 0; k < 3; k++) t += esphome::str_sprintf("K%d%s %.2f V  %.0f mA\n", k + 1, k == bateria.kanal ? "*" : "", bateria.kv[k], bateria.ki[k]);
    u_txt(kui.a[2], t + esphome::str_sprintf("Min %.2f  max %.2f V", bateria.vmin, bateria.vmax));
  }
  u_txt(kui.a[3], esphome::str_sprintf("Zuzyte %.0f mAh\nWladowane %.0f mAh\nEnergia %.2f Wh\nod ", bateria.u.zuzyte, bateria.u.wladowane, bateria.u.energia) +
                      koc_data(bateria.u.od));
  u_txt(kui.a[4], bateria_podsumowanie());
  u_txt(kui.a[5], bateria_poznana());
  u_txt(kui.a[6], bateria_test_txt());
}

#ifdef Z_REK_OT
#include "kafelki_ekran.h"
#include "ruch_ekran.h"
#include "can_ekran.h"
#include "licznik_ekran.h"
#endif

// ---------------------------------------------------------------------
//  Ustawienia: grupy jako siatka przycisków, w grupie wiersze
// ---------------------------------------------------------------------
// v0.62: grupy w sześciu działach; grupa spoza list trafia do ostatniego działu
// v0.94: osobny dział "Aktualizacje" (przed ostatnim); na zwykłej 2,8" nie ma na niego miejsca
#ifdef Z_REK_OT
constexpr int DZIALOW = 7, DZ_AKT = 5;
#else
constexpr int DZIALOW = 6;
#endif
struct Dzial {
  const char *nazwa, *opis;
  const char *grupy[4];
};
static const Dzial DZIALY[DZIALOW] = {
    {"Ekran", "jasnosc, motyw, dotyk", {"Ekran", "Oszczedzanie", "Dotyk, dioda"}},
    {"Dzwiek i alarmy", "glosnosc, ostrzezenia", {"Dzwiek", "Alarmy"}},
    {"Dom", "Home Assistant, raport", {"Dom z daleka", "Raport dnia", "Przypomnienia", "Rekuperator"}},
    {"Siec i pogoda", "Wi-Fi, prognoza", {}},
    {"Czujniki, bateria", "korekty, karta SD", {"Czujniki", "Karta SD"}},
    #ifdef Z_REK_OT
    {"Aktualizacje", "wersja, co nowego", {}},
    {"Modul", "info, kafelki, RAM", {}},
    #else
    {"Modul", "aktualizacje, info, RAM", {}},
    #endif
};
inline int dzial_grupy(const char *g) {
  for (int d = 0; d < DZIALOW; d++)
    for (const char *x : DZIALY[d].grupy)
      if (x && strcmp(x, g) == 0) return d;
  return DZIALOW - 1;
}
inline void (*dzial_modul)(lv_obj_t *) = nullptr;  // aktualizacje: dział Aktualizacje albo góra działu Modul (nowosci.h)
inline void (*dzial_dom)(lv_obj_t *) = nullptr;  // v0.94: Home Assistant
inline void (*dzial_siec)(lv_obj_t *) = nullptr;  // v0.64: aktualizacja ze strony pod klawiszami działu (nowosci.h)
inline void buduj_ustawienia(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  if (kui.grupa < 0 && !kui.tylko_funkcja) {
    lv_obj_t *r = nullptr;
    if (kui.dzial < 0) {
      for (int d = 0; d < DZIALOW; d++) {
        if (d % 2 == 0) r = u_rzad(l, 42);
        lv_obj_t *k = u_kafel_opis(r, 149, 42, TL(DZIALY[d].nazwa), TL(DZIALY[d].opis), A_DZIAL0 + d, false);
        u_przycisk_kolor(k, 0x37474F);  // jak klawisze w menu, więc napis biały także w jasnych motywach
        for (int i = 0; i < 2; i++) lv_obj_set_style_text_color(lv_obj_get_child(k, i), i ? lv_color_hex(0xE0E6EC) : lv_color_white(), 0);
      }
      for (int i = 0; i < kui.spis(); i++)
        if (kui.poz[i].naglowek() && kui.poz[i].format && kui.poz[i].format[0] == '*') {
          u_przycisk_szer(l, "Ustawienia funkcji modulu", LV_EVENT_CLICKED, A_UST_FUNKCJI);
          break;
        }
      kui.a[1] = u_opis(l, "", 0xC8D0D8);
      if (sync_modul.podglad && sync_modul.chce_kociol) u_przycisk_szer(l, LV_SYMBOL_REFRESH " Szukaj pieca ponownie", LV_EVENT_CLICKED, A_SZUKAJ);
      return;
    }
    int n = 0;
    auto dodaj = [&](const char *t, int akcja, uint32_t kol = 0) {
      if (n++ % 2 == 0) r = u_rzad(l, 42);
      lv_obj_set_size(u_przycisk(r, t, akcja_cb, LV_EVENT_CLICKED, akcja, kol, &lv_font_montserrat_16), 149, 42);
    };
    if (kui.dzial == 1) dodaj("Budziki", A_BUDZIKI);
    if (kui.dzial == DZIALOW - 1) {
      #ifdef Z_REK_OT
      kafle_klawisze(l);
      dodaj("Info", A_INFO), dodaj("Dziennik zdarzen", A_DZIENNIK);
      #else
      if (dzial_modul) dzial_modul(l);
      dodaj("Info", A_INFO), dodaj("Co nowego", A_CONOWEGO), dodaj("Dziennik zdarzen", A_DZIENNIK);
      #endif
    }
    #ifdef Z_REK_OT
    if (kui.dzial == DZ_AKT && dzial_modul) dzial_modul(l);
    #endif
    if (kui.dzial == 3) dodaj("Siec Wi-Fi", A_WIFI), dodaj("Pogoda", A_PROGNOZA), dodaj("Zasieg 7 dni", A_SIECWYK), dodaj("Monitoruj sieci", A_MONITOR);
    if (kui.dzial == 4) dodaj("Podlaczone", A_URZ);
    #ifdef Z_BME
    if (kui.dzial == 4) dodaj("Obslugiwane", A_OBS);
    #endif
    #ifdef Z_REK_OT
    if (kui.dzial == 2 && dzial_dom) dzial_dom(l), dodaj("Domownicy", A_DOM);
    #endif
    if (kui.dzial == 4 && bateria.wl) dodaj("Bateria", A_BATERIA);
    #if defined(POBOR_ZEWN) && !defined(Z_LICZNIK)
    if (kui.dzial == 4 && !bateria.wl) dodaj("Test poboru", A_POBOR);
    #endif
    #ifdef Z_GPS
    if (kui.dzial == 4) dodaj("GPS", A_GPS);
    #endif
    #ifdef Z_BME
    if (kui.dzial == 4) dodaj("Wejscia", A_WEJ), dodaj("Wyjscia", A_WYJ), dodaj("8 x DHT22", A_DHT8);
    if (kui.dzial == 4 && ruch.jest()) dodaj(ruch.zyro() ? "Przechyl" : "Kompas", A_RUCH);
    #endif
    #ifdef Z_CAN
    if (kui.dzial == 4) dodaj("Nasluch CAN", A_CAN);
    #endif
    for (int i = 0; i < kui.spis(); i++) {
      const Pozycja &x = kui.poz[i];
      if (!x.naglowek() || (x.format && x.format[0] == '*')) continue;
      const char *t = x.format ? x.format : x.nazwa;
      if (dzial_grupy(t) == kui.dzial) dodaj(t, A_GRUPA0 + i);
    }
    if (kui.dzial == 0) dodaj("Obroc ekran", A_OBROC), dodaj("Pokaz (demo)", A_POKAZ);
    if (kui.dzial == 0) {
      lv_obj_add_event_cb(lv_obj_get_child(r, -1), akcja_cb, LV_EVENT_LONG_PRESSED, (void *) (intptr_t) A_POKAZ_KOLO);
      u_opis(l, "Pokaz: modul sam przechodzi po najciekawszych ekranach. Przytrzymaj klawisz, zeby powtarzal go w kolko.");
    }
    if (kui.dzial == 3 && dzial_siec) dzial_siec(l);
    return;
  }
  if (kui.grupa < 0) {  // ustawienia funkcji
    Przycisk p[26];
    int n = 0;
    for (int i = 0; i < kui.spis() && n < 22; i++) {
      const Pozycja &x = kui.poz[i];
      if (!x.naglowek()) continue;
      if (x.format && x.format[0] == '*') p[n++] = {x.format + 1, A_GRUPA0 + i, 0};
    }
    if (n) u_menu(l, p, n, n > 12 ? 30 : 32, F12);
    else u_opis(l, "Ten modul nie ma funkcji - tylko mierzy i pokazuje. Funkcje wybiera sie w Menu -> Ustaw funkcje.");
    return;
  }
  for (int i = kui.grupa + 1; i < kui.spis() && !kui.poz[i].naglowek(); i++) {
    Pozycja &p = kui.poz[i];
    if (p.opis()) {
      u_opis(l, p.nazwa);
      continue;
    }
    lv_obj_t *r = u_rzad(l, 28, &st_wiersz);
    lv_obj_t *n = u_napis(r, p.nazwa, F12, 0xE0E6EC);
    if (p.przycisk || p.tekst) {
      // przycisk z tekstem: tekst zastępuje nazwę (np. który dźwięk zagrał); sam tekst stoi po prawej
      if (p.przycisk && p.tekst) kui.wart[i] = n;
      lv_obj_set_width(n, p.przycisk ? 10 : LV_SIZE_CONTENT);
      if (p.przycisk) {
        lv_obj_set_flex_grow(n, 1);
        lv_label_set_long_mode(n, LV_LABEL_LONG_CLIP);
        lv_obj_set_size(u_przycisk(r, p.przycisk, akcja_cb, p.przytrzymaj() ? LV_EVENT_LONG_PRESSED : LV_EVENT_CLICKED, p.akcja, p.przytrzymaj() ? 0xB23A3A : 0, F12), 84, 25);
      } else {
        lv_obj_t *w = kui.wart[i] = u_napis(r, "", F12, 0xFFFFFF);
        lv_obj_set_width(w, 10);
        lv_obj_set_flex_grow(w, 1);
        lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_long_mode(w, LV_LABEL_LONG_CLIP);
        lv_obj_set_style_pad_right(r, 8, 0);
      }
      continue;
    }
    lv_obj_set_width(n, 10);
    lv_obj_set_flex_grow(n, 1);
    if (p.wl) {
      lv_obj_t *b = u_przycisk(r, "--", poz_cb, LV_EVENT_CLICKED, i * 2 + 1);
      lv_obj_set_size(b, 60, 25);
      kui.wart[i] = lv_obj_get_child(b, 0);
      continue;
    }
    for (int j = 0; j < 2; j++) {
      lv_obj_t *b = u_przycisk(r, j ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, poz_cb, LV_EVENT_SHORT_CLICKED, i * 2 + j);
      lv_obj_add_event_cb(b, poz_cb, p.przytrzymaj() ? LV_EVENT_LONG_PRESSED : LV_EVENT_LONG_PRESSED_REPEAT, (void *) (intptr_t) (i * 2 + j));
      lv_obj_set_size(b, 34, 25);
      if (j) break;
      lv_obj_t *w = kui.wart[i] = u_napis(r, "--", F12, 0xFFFFFF);
      lv_obj_set_width(w, p.wybor ? 104 : 74);
      lv_label_set_long_mode(w, LV_LABEL_LONG_CLIP);
      lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
    }
  }
  if (kui.grupa + 1 < kui.spis() && strcmp(kui.poz[kui.grupa + 1].nazwa, "Wejscie") == 0) {
    kui.a[0] = u_opis(l, "", 0xC8D0D8);
    u_opis(l, "P00-P17: ekspander. IO16 / IO17 / IO35: wprost do plytki; IO16 / IO17 po restarcie.");
  }
}
inline void odswiez_ustawienia() {
  if (kui.a[1]) u_txt(kui.a[1], sync_modul.opis());
  if (kui.a[0]) {
    auto st = [](int r, bool pracuje) {
      int x = wejscia.stan(r);
      return x < 0 ? std::string("--") : std::string(x ? TL("wysoki") : TL("niski")) + (pracuje ? TL(" (wlaczone)") : TL(" (wylaczone)"));
    };
    u_txt(kui.a[0], wejscia.opis() + TL("\nPodajnik: ") + st(R_PODAJNIK, koc.aktywny) + TL("   Pompa: ") + st(R_POMPA, pompa.aktywny) +
                        TL("\nZasilanie pieca: ") + st(R_ZASILANIE, wejscia.praca[R_ZASILANIE]));
  }
  for (int i = 0; i < kui.spis(); i++) {
    Pozycja &p = kui.poz[i];
    if (!kui.wart[i]) continue;
    if (p.tekst) u_txt(kui.wart[i], p.tekst());
    if (p.liczba) u_txt(kui.wart[i], esphome::str_sprintf(p.format, p.liczba->state));
    if (p.wybor) u_txt(kui.wart[i], pogoda::bez_ogonkow(p.wybor->current_option().c_str()));
    if (p.wl) u_txt(kui.wart[i], p.wl->state ? TL("TAK") : TL("NIE"));
    if (p.u) u_txt(kui.wart[i], p.u->opcje ? std::string(p.u->opcje[(int) p.u->get()]) : esphome::str_sprintf(p.format, p.u->get()));
  }
}

// ---------------------------------------------------------------------
//  Ekrany podrzędne: budowa, odświeżanie, powrót
// ---------------------------------------------------------------------
inline void buduj_kopie(lv_obj_t *l);  // kopia.h
inline void buduj_urzadzenia(lv_obj_t *l);  // urzadzenia.h
#ifdef Z_BME
inline std::string buduj_urz1(lv_obj_t *l);  // urz_ekran.h
#ifdef Z_BME  // we_ekran.h
inline void buduj_dht8(lv_obj_t *);
inline void buduj_dht81(lv_obj_t *);
inline void buduj_wyj(lv_obj_t *);
inline void buduj_wyj1(lv_obj_t *);
inline void buduj_obs(lv_obj_t *);
inline std::string buduj_obs1(lv_obj_t *);
inline void buduj_wej(lv_obj_t *l);
inline void buduj_wejnogi(lv_obj_t *l);
inline void buduj_wej1(lv_obj_t *l);
inline int wej_skad();
#endif
#endif
inline const char *buduj_ekran(lv_obj_t *lista, int ekran) {
  switch (ekran) {
    case E_ZASYP: buduj_zasyp(lista); return TL("Wegiel");
    case E_DODAJ: buduj_dodaj(lista); return TL("Dodaj zaladunek");
    case E_POPIOL: buduj_popiol(lista); return TL("Popiol");
    case E_SPALANIE: buduj_spalanie(lista); return TL("Spalanie");
    case E_PORCJA: buduj_porcje(lista); return TL("Porcja");
    case E_AKW: buduj_akw(lista); return kui.co == V_REKUPERACJA ? TL("Rekuperacja") : TL("Akwarium");
    case E_HARM: buduj_harm(lista); return TL("Harmonogram");
    case E_MODULY: buduj_moduly(lista); return TL("Wybierz modul");
    case E_MENU: buduj_menu(lista); return "Menu";
    case E_GRY: gry.buduj(lista); return TL("Gry");
    case E_WEBASTO: webasto.buduj(lista); return "Webasto";
    case E_ZDALNY: buduj_zdalny(lista); return TL("Dom z daleka");
    case E_REK_HTTP: rek_http.buduj(lista); return TL("Rekuperacja");
    case E_FUNKCJA: buduj_funkcje(lista); return TL("Funkcja modulu");
    case E_CZUJNIKI: buduj_czujniki(lista); return TL("Czujniki");
    case E_MAG: buduj_magistrale(lista); return TL("Magistrala");
    case E_BUDZIKI: buduj_budziki(lista); return TL("Zegar i budziki");
    case E_BUDZIK: buduj_budzik(lista); return TL("Budzik");
    case E_WPIS: return buduj_wpis(lista);
    case E_DOM: domownicy.buduj_osoby(lista); return TL("Domownicy");
    case E_PIN: domownicy.buduj_pin(lista); return domownicy.tytul_pin();
    case E_PANEL: domownicy.buduj_panel(lista); return domownicy.tytul_panel();
    case E_SERWIS: domownicy.buduj_serwis(lista); return TL("Serwis");
    case E_WIFI: buduj_wifi(lista); return TL("Siec Wi-Fi");
    case E_POGODA: buduj_pogode(lista); return TL("Pogoda");
    case E_MIASTA: buduj_miasta(lista); return TL("Wyniki");
    case E_PODLACZ: buduj_podlaczenia(lista); return TL("Podlaczenia");
    case E_BATERIA: buduj_baterie(lista); return TL("Bateria");
    #ifdef PELNY_POBOR
    case E_POBOR: buduj_pobor(lista); return TL("Pobor pradu");
    #endif
    case E_BATUST: buduj_batust(lista); return TL("Bateria - ustawienia");
    case E_BATCYKLE: buduj_batcykle(lista); return TL("Bateria - cykle");
    case E_BATWYKRES: buduj_batwykres(lista); return TL("Bateria - wykres");
    case E_SIECWYK: buduj_siecwyk(lista); return TL("Zasieg Wi-Fi");
    #ifdef Z_BME
    case E_CISWYK: buduj_batwykres(lista); return TL("Cisnienie");
    #ifdef Z_BME
    case E_RUCH: return buduj_ruch(lista);
    #endif
    #ifdef Z_CAN
    case E_CAN: buduj_can(lista); return TL("Nasluch CAN");
    #endif
    #endif
    #ifdef Z_REK_OT
    case E_REK_OT: buduj_rek_ot(lista); return TL("Parametry rekuperatora");
    case E_KAFLE: buduj_kafle(lista); return TL("Uklad kafelkow");
    case E_KAFNAZWA: return buduj_kafnazwa(lista);
    case E_PRACA: buduj_prace(lista); return TL("Praca czujnikow");
    case E_PRACA1: return buduj_prace1(lista);
    case E_EKRANY: return buduj_ekrany(lista);
    case E_KOMPDOD: return buduj_kompdodaj(lista);
    #endif
    #ifdef Z_LICZNIK
    case E_LICZNIKI: buduj_liczniki(lista); return TL("Liczniki");
    case E_LICZNIK: return buduj_licznik(lista);
    case E_LICPROFIL: buduj_licprofil(lista); return TL("Co liczymy?");
    case E_LICUST: buduj_licust(lista); return TL("Ustawienia licznika");
    case E_LICKAL: buduj_lickal(lista); return TL("Kalibracja");
    case E_LICSYG: buduj_licsyg(lista); return TL("Sprawdz sygnal");
    case E_LICTANK: buduj_lictank(lista); return lic().paliwo() ? TL("Tankowanie") : TL("Zasyp");
    case E_LICWYK: return buduj_licwyk(lista);
    case E_LICTEST: return buduj_lictest(lista);
    #endif
    case E_KOPIA: buduj_kopie(lista); return TL("Kopia ustawien");
    #ifdef Z_BME
    case E_WEJ: buduj_wej(lista); return TL("Wejscia");
    case E_WEJNOGI: buduj_wejnogi(lista); return TL("Dotknij nogi");
    case E_DHT8: buduj_dht8(lista); return TL("Czujniki DHT22");
    case E_DHT81: buduj_dht81(lista); return "DHT22";
    case E_OBS: buduj_obs(lista); return TL("Obslugiwane");
    case E_OBS1: {
      static std::string t;
      return (t = buduj_obs1(lista)).c_str();
    }
    case E_WYJ: buduj_wyj(lista); return TL("Wyjscia");
    case E_WYJ1: buduj_wyj1(lista); return TL("Wyjscie");
    case E_WEJ1: buduj_wej1(lista); return TL("Wejscie");
    case E_URZ1: {
      static std::string t;
      t = buduj_urz1(lista);
      return t.c_str();
    }
    #endif
    case E_URZ: buduj_urzadzenia(lista); return TL("Podlaczone");
    case E_WPS: buduj_wps(lista); return TL("Laczenie przez WPS");
    case E_MONITOR: buduj_monitor(lista); return TL("Monitor sieci");
    case E_MONPLIKI: buduj_monpliki(lista); return TL("Zapisane");
    #ifdef Z_GPS
    case E_GPS: jazda.buduj(lista); return "GPS";
    #endif
    case E_CONOWEGO: {
      static std::string t;  // tytuł czyta wywołujący
      co_nowego.buduj(lista);
      return (t = co_nowego.tytul()).c_str();
    }
    default: break;
  }
  const char *t = kui.grupa >= 0 && kui.grupa < kui.spis() ? kui.poz[kui.grupa].nazwa : kui.tylko_funkcja ? TL("Ustawienia funkcji") : kui.dzial >= 0 ? TL(DZIALY[kui.dzial].nazwa) : TL("Ustawienia");
  buduj_ustawienia(lista);
  return t;
}
inline const char *utworz_podrzedna(lv_obj_t *lista, int ekran) {
  usun_podrzedna(lista);
  lv_obj_clean(lista);  // pusty napis z YAML (pierwsze otwarcie po starcie) przesuwałby wiersze
  kui.otwarty = ekran;
  kui.lista = lista;
  lv_obj_scroll_to_y(lista, 0, LV_ANIM_OFF);
  if (kui.odsw) {
    // wszędzie, gdzie moduł czegoś szuka, ta sama ikona w prawym górnym rogu
    if (ekran == E_MODULY || ekran == E_WIFI || ekran == E_POGODA || ekran == E_URZ || ekran == E_CZUJNIKI || ekran == E_PODLACZ) lv_obj_remove_flag(kui.odsw, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(kui.odsw, LV_OBJ_FLAG_HIDDEN);
  }
  return buduj_ekran(lista, ekran);
}
inline void odswiez_podrzedna() {
  switch (kui.otwarty) {
    case E_ZASYP: odswiez_zasyp(); break;
    case E_SPALANIE: odswiez_spalanie(); break;
    case E_PORCJA: odswiez_porcje(); break;
    case E_POPIOL: odswiez_popiol(); break;
    case E_DODAJ: odswiez_dodaj(); break;
    case E_AKW: odswiez_akw(); break;
    case E_MODULY: odswiez_moduly(); break;
    case E_PIN: domownicy.odswiez_pin(); break;
    case E_PANEL: domownicy.odswiez_panel(); break;
    case E_GRY: gry.odswiez(); break;
    case E_WEBASTO: webasto.odswiez(); break;
    case E_ZDALNY: odswiez_zdalny(); break;
    case E_REK_HTTP: rek_http.odswiez(); break;
    case E_HARM: odswiez_harm(); break;
    case E_USTAWIENIA: odswiez_ustawienia(); break;
    case E_CZUJNIKI: odswiez_czujniki(); break;
    case E_MAG: odswiez_magistrale(); break;
    case E_BUDZIKI: odswiez_budziki(); break;
    case E_BUDZIK: odswiez_budzik(); break;
    case E_WIFI: odswiez_wifi(); break;
    case E_POGODA: odswiez_pogode(); break;
    case E_MIASTA: odswiez_miasta(); break;
    case E_PODLACZ: odswiez_podlaczenia(); break;
    case E_BATERIA: odswiez_baterie(); break;
    #ifdef PELNY_POBOR
    case E_POBOR: u_txt(kui.a[0], pobor_txt()); break;
    #endif
    case E_BATUST: odswiez_batust(); break;
    case E_BATCYKLE: odswiez_batcykle(); break;
    case E_BATWYKRES: odswiez_batwykres(); break;
    case E_SIECWYK: odswiez_siecwyk(); break;
    #ifdef Z_BME
    case E_CISWYK: odswiez_batwykres(); break;
    #endif
    #ifdef Z_REK_OT
    case E_REK_OT: odswiez_rek_ot(); break;
    case E_KAFLE: odswiez_kafle(); break;
    case E_PRACA: odswiez_prace(); break;
    case E_PRACA1: odswiez_prace1(); break;
    #endif
    #ifdef Z_LICZNIK
    case E_LICZNIKI: odswiez_liczniki(); break;
    case E_LICZNIK: odswiez_licznik(); break;
    case E_LICKAL: odswiez_lickal(); break;
    case E_LICSYG: odswiez_licsyg(); break;
    case E_LICTANK: odswiez_lictank(); break;
    case E_LICWYK: odswiez_licwyk(); break;
    case E_LICTEST: odswiez_lictest(); break;
    #endif
    case E_WPS: odswiez_wps(); break;
    case E_MONITOR: odswiez_monitor(); break;
    #ifdef Z_GPS
    case E_GPS: jazda.odswiez(); break;
    #endif
    default: break;
  }
  duzy.odswiez();
}
// ten sam ekran od nowa (zmieniła się lista); po zakończeniu obsługi kliknięcia
inline void przebuduj(void *) {
#ifdef Z_REK_OT
  if ((kui.otwarty < E_LICZNIK || kui.otwarty > E_EKRANY) && kui.otwarty != E_USTAWIENIA && kui.otwarty != E_KAFLE && kui.otwarty != E_PRACA)  // klucz_www.h: adres strony ma zostać na widoku
#endif
  if (kui.otwarty != E_MODULY && kui.otwarty != E_WIFI && kui.otwarty != E_CZUJNIKI && kui.otwarty != E_MIASTA &&
      kui.otwarty != E_GRY && kui.otwarty != E_WEBASTO && kui.otwarty != E_ZDALNY && kui.otwarty != E_MONPLIKI && kui.otwarty != E_GPS) return;
  const int32_t y = lv_obj_get_scroll_y(kui.lista);
  utworz_podrzedna(kui.lista, kui.otwarty);
  odswiez_podrzedna();
  lv_obj_update_layout(kui.lista);
  lv_obj_scroll_to_y(kui.lista, y, LV_ANIM_OFF);
}
inline int poprzedni_() {
  switch (kui.otwarty) {
    case E_USTAWIENIA:
      if (kui.grupa >= 0 && kui.skad == E_USTAWIENIA) return E_USTAWIENIA;
      if (kui.grupa >= 0 && kui.skad == E_MAG) return E_MAG;
      return kui.tylko_funkcja ? kui.funkcja_z_ust ? E_USTAWIENIA : E_FUNKCJA : kui.dzial >= 0 ? E_USTAWIENIA : E_MENU;
    case E_FUNKCJA: case E_MODULY: case E_BUDZIKI: case E_GRY: case E_DOM: case E_ZDALNY: return E_MENU;
    case E_WIFI: return domownicy.serwis() ? E_MENU : E_USTAWIENIA;  // E_MENU: serwis wraca do siebie (poprzedni)
    case E_WEBASTO: case E_REK_HTTP: return domownicy.jest(domownicy.osoba) ? E_MENU : E_FUNKCJA;
    case E_PIN: return domownicy.jest(domownicy.osoba) ? E_PANEL : E_DOM;
    case E_SERWIS: return domownicy.jest(domownicy.osoba) ? E_PANEL : E_DOM;
    case E_CZUJNIKI: case E_MAG: return E_FUNKCJA;
    case E_PODLACZ: return kui.skad == E_FUNKCJA ? E_FUNKCJA : 0;
    case E_WPS: case E_MONITOR: return E_WIFI;
    case E_DODAJ: return E_ZASYP;
    case E_GPS: return kui.skad == E_USTAWIENIA || kui.skad == E_FUNKCJA || !kui.skad ? kui.skad : E_MENU;
    case E_MONPLIKI: return mon_plik.empty() ? monitor.trwa() ? E_MONITOR : E_WIFI : E_MONPLIKI;
    case E_CONOWEGO: return kui.skad != E_USTAWIENIA ? 0 : co_nowego.otwarta >= 0 ? E_CONOWEGO : E_USTAWIENIA;
    case E_CISWYK: return kui.skad == E_CZUJNIKI ? E_CZUJNIKI : 0;
    #ifdef Z_BME
    case E_RUCH: return kui.skad == E_MENU || kui.skad == E_CZUJNIKI || kui.skad == E_USTAWIENIA ? kui.skad : 0;
    #endif
    #ifdef Z_CAN
    case E_CAN: return kui.skad == E_MENU || kui.skad == E_USTAWIENIA ? kui.skad : 0;
    #endif
    #ifdef Z_REK_OT
    case E_AKW: return kui.co == V_REKUPERACJA && kui.akw_cz >= REK_OT0 ? E_REK_OT : 0;
    case E_KAFLE: case E_PRACA: return E_USTAWIENIA;
    case E_KAFNAZWA: return E_KAFLE;
    case E_PRACA1: return E_PRACA;
    case E_EKRANY: return komp_prop ? 0 : E_USTAWIENIA;
    case E_KOMPDOD: return 0;
    #endif
    #ifdef Z_LICZNIK
    case E_LICZNIKI: return lic_skad;
    case E_LICZNIK: return lic_glowny ? 0 : E_LICZNIKI;
    case E_LICPROFIL: return lic().wl() ? E_LICUST : lic_glowny ? 0 : E_LICZNIKI;
    case E_LICUST: case E_LICTANK: case E_LICWYK: case E_LICTEST: return lic_dom ? 0 : E_LICZNIK;
    case E_LICKAL: case E_LICSYG: return E_LICUST;
    #endif
    case E_SIECWYK: return kui.skad == E_WIFI || kui.skad == E_USTAWIENIA ? kui.skad : 0;
    case E_BATCYKLE: case E_BATUST: case E_POBOR: return E_BATERIA;
    case E_KOPIA: return E_USTAWIENIA;
    case E_URZ1: return E_URZ;
    #ifdef Z_BME
    case E_WEJ: return E_USTAWIENIA;
    case E_WEJNOGI: return E_URZ1;
    case E_WYJ: case E_OBS: case E_DHT8: return E_USTAWIENIA;
    case E_DHT81: return E_DHT8;
    case E_OBS1: return E_OBS;
    case E_WYJ1: return E_WYJ;
    case E_WEJ1: return wej_skad();
    #endif
    case E_URZ: return E_USTAWIENIA;
    case E_BUDZIK: return E_BUDZIKI;
    case E_MIASTA: return E_POGODA;
    case E_WPIS:
      #ifdef Z_REK_OT
      if (wpis.wroc) return wpis.wroc;
      if (wpis.co == W_KOMP) return 0;
      #endif
      return wpis.co == W_IMIE ? E_SERWIS : wpis.co == W_KLAWISZ ? E_PANEL : wpis.co == W_KOD ? 53 /* E_GPS */ : wpis.co == W_CZUJNIK ? E_CZUJNIKI : wpis.co == W_MIASTO ? E_POGODA : wpis.co >= W_SIEC ? E_WIFI : E_FUNKCJA;
    default: return 0;
  }
}

// dokąd wraca przycisk "Wroc": ekran podrzędny albo 0 = ekran główny;
// zalogowany domownik wraca do swojego panelu, a serwis do menu serwisowego
inline int poprzedni() {
  const int p = poprzedni_();
  if (!domownicy.jest(domownicy.osoba) || (p != 0 && p != E_MENU)) return p;
  switch (kui.otwarty) {
    case E_HARM: case E_BUDZIKI: case E_GRY: case E_WEBASTO: return E_PANEL;
    case E_USTAWIENIA: case E_FUNKCJA: case E_WIFI: case E_MAG: case E_PODLACZ: return domownicy.serwis() ? E_SERWIS : p;
    default: return p;
  }
}

}  // namespace kolaj
