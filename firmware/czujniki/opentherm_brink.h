// OpenTherm (strona nadrzędna) dla rekuperatorów Brink Renovent HR. 
// Zapisy: ID 71 = żądany wydatek 0-100 % (od 0.3.0) i I1 na czas próby (od 0.4.7, ProbaI1). ID 71 jest konieczny: rekuperator, który widzi OpenTherm, a nie dostał wydatku, stoi na 0.
// Przełącznik ścienny na biegu 2 albo 3 ma pierwszeństwo przed OpenTherm (instrukcja Brinka).
// Adapter: materialy/opentherm-adapter (U1 nadaje, U2 odbiera). Numery ID 70-91 wg OpenTherm 2.x (wentylacja),
// znaczenie TSP Brinka wg otwartych projektów (README w pomysly.md); w HR Small jeszcze niepotwierdzone.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

#ifndef IRAM_ATTR
#define IRAM_ATTR
#endif

namespace ot {

inline bool nieparzyste(uint32_t r) { return __builtin_popcount(r) & 1; }
// ramka READ-DATA: bit parzystości, typ 000, 4 bity zapasu, ID, dane
inline uint32_t pytanie(uint8_t id, uint8_t hb = 0, uint8_t lb = 0) {
  uint32_t r = (uint32_t) id << 16 | (uint32_t) hb << 8 | lb;
  return nieparzyste(r) ? r | 0x80000000u : r;
}
// ramka WRITE-DATA ID 71: żądany wydatek w % największego
static const uint8_t ID_WYDATEK = 71;
inline uint32_t polecenie(uint8_t proc) {
  const uint32_t r = 0x10000000u | (uint32_t) ID_WYDATEK << 16 | (proc > 100 ? 100 : proc);
  return nieparzyste(r) ? r | 0x80000000u : r;
}
// WRITE-DATA ID 89: zapis jednego parametru rekuperatora (TSP); używany wyłącznie dla I1
inline uint32_t zapis_tsp(uint8_t tsp, uint8_t v) {
  const uint32_t r = 0x10000000u | 89u << 16 | (uint32_t) tsp << 8 | v;
  return nieparzyste(r) ? r | 0x80000000u : r;
}
enum Wynik : uint8_t { W_DOBRZE, W_NIEZNANE, W_ZLE_DANE, W_PARZYSTOSC, W_INNE, W_ZAKLOCENIE, W_CISZA };
// ESPHome i esp_timer liczą milisekundy osobno i mogą się różnić o 1 ms: "od" bywa odrobinę późniejsze niż "ms"
inline uint32_t minelo(uint32_t ms, uint32_t od) { return od - ms - 1 < 1000 ? 0 : ms - od; }
inline const char *opis(Wynik w) {
  static const char *const O[] = {"OK", "rekuperator nie zna tego parametru", "zle dane", "blad parzystosci",
                                  "odpowiedz na co innego", "zaklocenie", "brak odpowiedzi"};
  return O[w];
}
inline Wynik ocen(uint32_t pyt, uint32_t odp) {
  if (nieparzyste(odp)) return W_PARZYSTOSC;
  if (((odp ^ pyt) >> 16 & 0xFF) != 0) return W_INNE;
  const bool zapis = (pyt >> 28 & 7) == 1;
  switch (odp >> 28 & 7) {
    case 4: return zapis ? W_INNE : W_DOBRZE;  // READ-ACK
    case 5: return zapis ? W_DOBRZE : W_INNE;  // WRITE-ACK
    case 6: return W_ZLE_DANE;   // DATA-INVALID
    case 7: return W_NIEZNANE;   // UNKNOWN-DATAID
    default: return W_INNE;
  }
}
inline float f88(uint32_t r) { return (int16_t) (r & 0xFFFF) / 256.0f; }

// Odbiór Manchester z czasów zboczy (przerwanie). Stan wysoki na nóżce = rekuperator daje duży prąd.
struct Odbiornik {
  enum Stan : uint8_t { SPI, CZEKA, START, BITY, GOTOWE, BLAD };
  volatile Stan stan{SPI};
  volatile uint32_t ramka{0}, kiedy{0}, zbocza{0};
  volatile uint8_t bit{0};
  void czekaj() { bit = 0, ramka = 0, stan = CZEKA; }
  void IRAM_ATTR __attribute__((always_inline)) zbocze(bool wysoki, uint32_t us) {
    zbocza = zbocza + 1;
    const uint32_t d = us - kiedy;
    switch (stan) {
      case CZEKA:
        if (wysoki) stan = START, kiedy = us;
        break;
      case START:
        if (!wysoki && d > 200 && d < 750) stan = BITY, kiedy = us;
        else stan = BLAD;
        break;
      case BITY:
        if (d <= 750) break;            // zmiana na granicy bitów
        if (d > 1400) { stan = BLAD; break; }
        kiedy = us;
        if (bit < 32) ramka = ramka << 1 | !wysoki, bit = bit + 1;
        else stan = wysoki ? BLAD : GOTOWE;  // bit stopu = 1
        break;
      default: break;
    }
  }
};

static const uint8_t TSP_I1 = 11;
struct Odczyt {
  uint8_t id, tsp;
};
// kolejka: jedno pytanie na sekundę; stan (ID 70) pytany tylko po zgodzie, bo niesie flagi strony nadrzędnej
// {89, 0} = nastawy U1-U3 (TSP 0-5), po jednym bajcie na obieg: prawie się nie zmieniają
static const Odczyt KOLEJKA[] = {{80, 0}, {82, 0}, {77, 0}, {89, 60}, {89, 61}, {89, 62}, {89, 63}, {89, 64},
                                 {89, 65}, {89, 66}, {89, 67}, {72, 0}, {89, 54}, {89, 68}, {89, 0}, {70, 0}};
static const int ILE = sizeof(KOLEJKA) / sizeof(KOLEJKA[0]);

struct Dane {
  float dwor = NAN, dom = NAN, wydajnosc = NAN, nawiew = NAN, wywiew = NAN, cisn_naw = NAN, cisn_wyw = NAN;
  int kod = -1, komunikat = -1, mroz = -1, stan = -1;
  int i1 = -128;  // stała nierównowaga I1 (TSP 11, zapis +100): nawiew minus wywiew, m3/h; -128 = nieznana
  uint32_t ok = 0, bledow = 0, cisz = 0;
  int u_b[6] = {-1, -1, -1, -1, -1, -1};
  float u(int i) const { return u_b[2 * i] < 0 || u_b[2 * i + 1] < 0 ? NAN : u_b[2 * i] | u_b[2 * i + 1] << 8; }  // nastawa U1-U3, m3/h
  int dolny_ = -1, dolny_tsp_ = -1;

  void przyjmij(const Odczyt &o, uint32_t r) {
    const uint8_t lb = r & 0xFF, hb = r >> 8 & 0xFF;
    switch (o.id) {
      case 80: dwor = f88(r); return;
      case 82: dom = f88(r); return;
      case 77: wydajnosc = lb; return;
      case 72: kod = lb; return;
      case 70: stan = lb; return;
      case 89: break;
      default: return;
    }
    if (hb != o.tsp) return;  // odpowiedź na inny parametr
    if (o.tsp < 6) u_b[o.tsp] = lb;
    if (o.tsp == TSP_I1) i1 = lb - 100;
    if (o.tsp == 54) komunikat = lb;
    if (o.tsp == 68) mroz = lb;
    if (o.tsp < 60 || o.tsp > 67) return;
    if (!(o.tsp & 1)) { dolny_ = lb, dolny_tsp_ = o.tsp; return; }
    if (dolny_tsp_ != o.tsp - 1) return;  // brak pary: nie sklejać starego bajtu z nowym
    const float w = dolny_ | lb << 8;
    dolny_tsp_ = -1;
    (o.tsp == 61 ? nawiew : o.tsp == 63 ? wywiew : o.tsp == 65 ? cisn_naw : cisn_wyw) = w;
  }
  void brak() {  // po dłuższej ciszy nie pokazujemy starych liczb
    dwor = dom = wydajnosc = nawiew = wywiew = cisn_naw = cisn_wyw = NAN;
    kod = komunikat = mroz = stan = dolny_tsp_ = -1, i1 = -128;
    for (int &b : u_b) b = -1;
  }
};

// ID 72 oddaje też komunikaty pracy z menu rekuperatora (C3, C6), nie tylko usterki (F2, F5, F9, F10).
// Przy C3/C6 wentylator trzyma stałe ciśnienie, bo opór w kanale jest za duży; flaga usterki (ID 70, bit 0) jest wtedy zgaszona.
inline const char *opor(const Dane &d) {
  if (d.stan >= 0 && d.stan & 1) return "";
  return d.kod == 3 ? "duzy opor nawiewu" : d.kod == 6 ? "duzy opor wywiewu" : "";
}

// Biegi jak U1-U3 tego rekuperatora (70, 100, 150 m³/h) w % największego wydatku: 100 % = ok. 220 m³/h (pomiar 28.12: 39 % -> 86, 56 % -> 123, 83 % -> 183); 0 = postój
inline uint8_t procent(int bieg) {
  static const uint8_t P[4] = {0, 32, 45, 68};
  return P[bieg < 0 || bieg > 3 ? 1 : bieg];
}
// Cicha noc (0.5.0): w wybranych godzinach bieg 1 (i Auto) pracuje z mniejszym wydatkiem. Biegi 2 i 3, wietrzenie, boost,
// OFF i wydatek ręczny zostają bez zmian, bo wybrał je człowiek albo wilgoć. Bez pewnej godziny (m < 0) jak w dzień.
struct Noc {
  uint8_t wl = 0, m3h = 55;           // m³/h: 50 (najmniej w U1) - 70
  int16_t od = 22 * 60, do_ = 6 * 60;  // minuty od północy; okno może przechodzić przez północ, od == do = nigdy
  bool dobra() const { return wl < 2 && m3h >= 50 && m3h <= 70 && od >= 0 && od < 1440 && do_ >= 0 && do_ < 1440; }
  bool trwa(int m) const { return wl && m >= 0 && (od <= do_ ? m >= od && m < do_ : m >= od || m < do_); }
  uint8_t proc() const { return (m3h * 100 + 110) / 220; }  // 100 % = 220 m³/h
};
inline Noc noc;
inline uint32_t nz(uint32_t ms) { return ms ? ms : 1; }  // 0 = jeszcze nie; nie "ms | 1", bo wyprzedza zegar

// Próba nad- i podciśnienia: I1 zapisuje się w rekuperatorze na stałe, dlatego krótko, tylko na biegu 3 i zawsze z powrotem na 0.
// Najpierw 20 m3/h i odczyt; dopiero przyjęte pozwala na pełną wartość. Flaga „nasza” trafia do pamięci przed pierwszym
// zapisem, więc po restarcie moduł sam cofa zmianę. Wartości ustawionej przez człowieka na panelu nie rusza.
struct ProbaI1 {
  enum Stan { SPOKOJ, BADA, PROBA, PELNE, TRWA, WRACA };
  static const uint32_t NAJDLUZEJ_MS = 900000;
  Stan stan = SPOKOJ;
  int cel = 0, prob = 0, zlych = 0;
  bool czytaj = true, pisze = false;
  uint32_t od = 0, nast = 0;
  const char *opis = "wylaczona";
  void (*zapamietaj)(bool) = nullptr;

  int wartosc() const { return stan == WRACA ? 0 : stan == PROBA ? (cel > 0 ? 20 : -20) : cel; }
  void wracaj(const char *czemu, uint32_t ms) {
    if (stan == BADA) { stan = SPOKOJ, opis = czemu; return; }  // nic jeszcze nie zapisane
    stan = WRACA, czytaj = true, prob = zlych = 0, nast = ms, opis = czemu;
  }
  std::string tekst() const { return stan == WRACA ? std::string("Wracam na 0 (") + opis + ")" : opis; }
  void zacznij(int c, const char *przeszkoda, uint32_t ms) {
    if (stan != SPOKOJ) return;
    if (przeszkoda) { opis = przeszkoda; return; }
    stan = BADA, cel = c, czytaj = true, prob = zlych = 0, od = ms, nast = ms, opis = "sprawdzam I1";
  }
  bool dziala() const { return stan != SPOKOJ && stan != WRACA; }
  bool pora(uint32_t ms) const { return stan != SPOKOJ && (int32_t) (ms - nast) >= 0; }
  void wynik(bool dobry, int v, uint32_t ms) {
    nast = ms + (dobry ? 1500 : 500);  // między ramkami próby mieszczą się zwykłe odczyty
    if (pisze) { czytaj = true; return; }  // liczy się dopiero odczyt po zapisie
    if (!dobry) {
      if (++zlych >= 10 && stan != WRACA) wracaj("brak odczytu I1", ms);
      return;
    }
    zlych = 0;
    if (stan == BADA) {
      if (v) { stan = SPOKOJ, opis = "I1 na panelu nie jest 0, nie ruszam"; return; }
      if (zapamietaj) zapamietaj(true);
      stan = PROBA, czytaj = false, opis = "proba 20 m3/h";
    } else if (v != wartosc()) {
      czytaj = false;
      if (stan == TRWA) wracaj("I1 zmienione z zewnatrz", ms);
      else if (++prob >= 5 && stan != WRACA) wracaj("rekuperator nie przyjal", ms);
      else if (prob > 5) nast = ms + 30000;
    } else if (stan == WRACA) {
      stan = SPOKOJ;
      if (zapamietaj) zapamietaj(false);
    } else if (stan == PROBA) stan = PELNE, czytaj = false, prob = 0, opis = "przyjal 20, ustawiam cala";
    else stan = TRWA, nast = ms + 30000, opis = cel > 0 ? "NADCISNIENIE trwa" : "PODCISNIENIE trwa";
  }
};
struct Lacze {
  // na starcie zawsze bieg 1; postój tylko na czas, potem wraca wybrany bieg
  int bieg = 1;
  uint32_t postoj_od = 0, polecono = 0, przyjeto = 0;
  bool pisze = false;
  static const uint32_t POSTOJ_MS = 3600000, CO_MS = 8000, RECZNY_MS = 7200000;
  // wydatek w % zamiast biegu, na próby: najwyżej 2 h, kończy go też zmiana biegu; 0 = wyłączony
  uint8_t reczny = 0;
  uint32_t reczny_od = 0;
  void ustaw_reczny(int p, uint32_t ms) { reczny = p < 0 ? 0 : p > 100 ? 100 : p, reczny_od = nz(ms), polecono = 0; }
  uint8_t reczny_teraz(uint32_t ms) const { return reczny && minelo(ms, reczny_od) < RECZNY_MS ? reczny : 0; }
  bool postoj(uint32_t ms) {
    if (postoj_od && minelo(ms, postoj_od) >= POSTOJ_MS) postoj_od = 0;
    return postoj_od != 0;
  }
  void stoj(bool tak, uint32_t ms) { postoj_od = tak ? nz(ms) : 0, polecono = 0; }
  void ustaw(int b) { if (b >= 1 && b <= 3) bieg = b, postoj_od = 0, polecono = 0, reczny = 0; }
  uint8_t cichy = 0;             // % zamiast biegu 1 w czasie cichej nocy; 0 = dzień
  void ustaw_cichy(uint8_t p) { if (p != cichy) cichy = p, polecono = 0; }
  bool cicho() const { return cichy && bieg == 1; }
  uint8_t wydatek() const { return cicho() ? cichy : procent(bieg); }
  uint8_t zadane(uint32_t ms) {
    if (reczny && !reczny_teraz(ms)) reczny = 0;
    return postoj(ms) ? 0 : reczny ? reczny : wydatek();
  }
  bool sterowany(uint32_t ms) const { return przyjeto && minelo(ms, przyjeto) < 30000; }
  Odbiornik odb;
  Dane d;
  ProbaI1 i1;
  bool i1_teraz = false;
  const char *przeszkoda(uint32_t ms) {  // czemu próba I1 nie może trwać
    if (!polaczony(ms)) return "brak lacznosci";
    if (bieg != 3 || postoj(ms) || reczny_teraz(ms)) return "tylko na biegu 3";
    if (d.kod > 0 && d.kod != 3 && d.kod != 6) return "kod usterki";
    if (d.stan >= 0 && d.stan & 1) return "usterka";
    if (d.nawiew < 10 || d.wywiew < 10) return "przeplyw bliski 0";
    return nullptr;
  }
  void proba(int cel, uint32_t ms) { i1.zacznij(cel, przeszkoda(ms), ms); }
  bool pytaj_o_stan = false;
  int nr_u = 0;
  int nr = 0, spis = -1;         // spis: -1 = nie trwa, 0-21 = ID 70-91, dalej TSP 0-79
  uint32_t pyt = 0, wyslane = 0, nastepne = 0, ostatnie_ok = 0;
  Odczyt teraz{0, 0};
  bool czeka = false;
  Wynik wynik = W_CISZA;
  std::string wiersz;            // do dziennika, puste = nic nowego
  static const int SPIS = 22 + 80;

  void spisz() { if (spis < 0) spis = 0; }
  bool pora(uint32_t ms) const { return !czeka && (int32_t) (ms - nastepne) >= 0; }
  uint32_t nastepne_pytanie(uint32_t ms) {
    i1_teraz = false;
    pisze = !polecono || minelo(ms, polecono) >= CO_MS;  // polecenie przed pytaniami, powtarzane także w czasie spisu
    if (pisze) {
      polecono = nz(ms);
      teraz = {ID_WYDATEK, 0};
      return pyt = polecenie(zadane(ms));
    }
    if (i1.dziala()) {
      if (const char *p = przeszkoda(ms)) i1.wracaj(p, ms);
      else if (minelo(ms, i1.od) >= ProbaI1::NAJDLUZEJ_MS) i1.wracaj("minelo 15 minut", ms);
    }
    if ((i1_teraz = i1.pora(ms))) {
      teraz = {89, TSP_I1};
      i1.pisze = !i1.czytaj;
      return pyt = i1.pisze ? zapis_tsp(TSP_I1, i1.wartosc() + 100) : pytanie(89, TSP_I1);
    }
    if (spis >= 0) {
      if (spis == 0 && !pytaj_o_stan) spis = 1;
      teraz = spis < 22 ? Odczyt{(uint8_t) (70 + spis), 0} : Odczyt{89, (uint8_t) (spis - 22)};
    } else {
      teraz = KOLEJKA[nr];
      if (teraz.id == 70 && !pytaj_o_stan) teraz = KOLEJKA[nr = 0];
      else if (teraz.id == 89 && !teraz.tsp) teraz.tsp = nr_u < 6 ? nr_u : TSP_I1, nr_u = (nr_u + 1) % 7;
      nr = (nr + 1) % ILE;
    }
    // ID 70: górny bajt to flagi strony nadrzędnej, bit 0 = wentylacja włączona
    return pyt = pytanie(teraz.id, teraz.id == 70 ? 1 : teraz.tsp);
  }
  void wyslano(uint32_t ms) { czeka = true, wyslane = ms, nastepne = ms + 1000; }
  // true = jest wynik (dobry albo zły)
  bool sprawdz(uint32_t ms) {
    if (!czeka) return false;
    const auto s = odb.stan;
    if (s != Odbiornik::GOTOWE && s != Odbiornik::BLAD && minelo(ms, wyslane) < 900) return false;
    czeka = false;
    const uint32_t r = odb.ramka;
    wynik = s == Odbiornik::GOTOWE ? ocen(pyt, r) : s == Odbiornik::CZEKA ? W_CISZA : W_ZAKLOCENIE;
    odb.stan = Odbiornik::SPI;
    if ((int32_t) (nastepne - ms) < 150) nastepne = ms + 150;  // co najmniej 100 ms przerwy po odpowiedzi
    if (wynik <= W_ZLE_DANE) ostatnie_ok = ms;                 // rekuperator się odezwał
    if (wynik == W_DOBRZE && pisze) d.ok++, przyjeto = nz(ms);
    else if (wynik == W_DOBRZE) {
      d.ok++;
      if (!i1_teraz || !i1.pisze) d.przyjmij(teraz, r);
    }
    else if (wynik == W_CISZA) d.cisz++;
    else if (wynik > W_ZLE_DANE) d.bledow++;
    if (i1_teraz) i1.wynik(wynik == W_DOBRZE && (r >> 8 & 0xFF) == TSP_I1, (int) (r & 0xFF) - 100, ms);
    if (!polaczony(ms)) d.brak();
    wiersz.clear();
    if (spis >= 0 && !pisze && !i1_teraz) {
      char b[96];
      const int k = snprintf(b, sizeof b, teraz.id == 89 ? "SPIS ID 89 TSP %u: " : "SPIS ID %u: ", teraz.id == 89 ? teraz.tsp : teraz.id);
      if (wynik == W_DOBRZE) snprintf(b + k, sizeof b - k, "HB %u LB %u (%.2f)", (unsigned) (r >> 8 & 255), (unsigned) (r & 255), f88(r));
      else snprintf(b + k, sizeof b - k, "%s", opis(wynik));
      wiersz = b;
      if (++spis >= SPIS) spis = -1;
    }
    return true;
  }
  bool polaczony(uint32_t ms) const { return ostatnie_ok && minelo(ms, ostatnie_ok) < 20000; }
  std::string stan(uint32_t ms) const {
    if (polaczony(ms)) return spis >= 0 ? "Polaczony, spis parametrow " + std::to_string(spis) + "/" + std::to_string(SPIS) : "Polaczony";
    if (d.bledow + d.cisz < 3) return "Laczenie";
    return wynik == W_CISZA ? (odb.zbocza ? "Brak odpowiedzi" : "Cisza na linii: sprawdz przewody i adapter") : std::string("Blad: ") + opis(wynik);
  }
};

// Mały OLED 64x48: podpis, duża wartość, dopisek. Strony co 2 s, pomija to, czego rekuperator nie podaje.
struct Kartka {
  std::string tytul, duze, dol;
};
inline std::string liczba(const char *f, float v) {
  char b[16];
  snprintf(b, sizeof b, f, v);
  return b;
}
inline bool kartka(Lacze &l, int nr, uint32_t ms, const std::string &ip, Kartka &k) {
  const Dane &d = l.d;
  const auto jest = [](float v) { return !std::isnan(v); };
  if (l.spis >= 0) {  // spis trwa ok. 2 min: tylko postęp
    if (nr) return false;
    k = {"Spis param.", std::to_string(l.spis), "z " + std::to_string(Lacze::SPIS)};
    return true;
  }
  const uint32_t razem = d.ok + d.bledow + d.cisz;
  switch (nr) {
    case 0:
      if (l.polaczony(ms)) return false;
      if (razem < 3) k = {"Rekuperator", "...", "łączę"};
      else k = {"Rekuperator", "BRAK", l.wynik != W_CISZA ? "zakłócenia" : l.odb.zbocza ? "nie odpowiada" : "cisza na linii"};
      return true;
    case 1: k = {"Z dworu", liczba("%.1f°", d.dwor), "temperatura"}; return jest(d.dwor);
    case 2: k = {"Z domu", liczba("%.1f°", d.dom), "temperatura"}; return jest(d.dom);
    case 3:
      k = {l.postoj(ms) ? "POSTÓJ" : "Bieg " + std::to_string(l.bieg), liczba("%.0f%%", jest(d.wydajnosc) ? d.wydajnosc : l.zadane(ms)), l.sterowany(ms) ? "zadane " + std::to_string(l.zadane(ms)) : "nieprzyjęty"};
      return l.polaczony(ms);
    case 4: k = {"Nawiew", liczba("%.0f", d.nawiew), jest(d.wywiew) ? "wywiew " + liczba("%.0f", d.wywiew) : ""}; return jest(d.nawiew);
    case 5: k = {"Ciśn. naw.", liczba("%.0f", d.cisn_naw), jest(d.cisn_wyw) ? "wyw. " + liczba("%.0f Pa", d.cisn_wyw) : "Pa"}; return jest(d.cisn_naw);
    case 6:
      if (d.stan < 0) return false;
      k = {"Filtr", d.stan & 0x20 ? "WYM." : "OK", d.stan & 1 ? "USTERKA" : "bez usterki"};
      return true;
    case 7:
      if (d.kod <= 0) return false;
      if (*opor(d)) k = {d.kod == 3 ? "Opór naw." : "Opór wyw.", "KOD " + std::to_string(d.kod), "sprawdź filtr"};
      else k = {"Kod usterki", std::to_string(d.kod), ""};
      return true;
    case 8: k = {"Odbiór", liczba("%.0f%%", razem ? 100.0f * d.ok / razem : 0), "dobrych " + std::to_string(d.ok)}; return true;
    case 9: k = {"Wi-Fi", ip.empty() ? "BRAK" : "OK", ip}; return true;
  }
  return false;
}
static const int KARTEK = 10;
struct Ekranik {
  int nr = KARTEK - 1;
  uint32_t kiedy = 0;
  Kartka k;
  void nastepna(Lacze &l, uint32_t ms, const std::string &ip) {
    const bool zmiana = !kiedy || ms - kiedy >= 1900;
    if (!zmiana && kartka(l, nr, ms, ip, k)) return;  // ta sama strona, świeża wartość
    kiedy = ms ? ms : 1;
    for (int i = 0; i < KARTEK; i++) {
      nr = (nr + 1) % KARTEK;
      if (kartka(l, nr, ms, ip, k)) return;
    }
  }
};
}  // namespace ot

#ifdef USE_ESP32
#include "driver/gpio.h"
#include "esp_timer.h"
namespace ot {
inline Lacze lacze;
inline gpio_num_t pin_we, pin_wy;
inline uint32_t millis() { return (uint32_t) (esp_timer_get_time() / 1000); }
inline void przerwanie(void *) { lacze.odb.zbocze(gpio_get_level(pin_we), (uint32_t) esp_timer_get_time()); }
inline void start(int we, int wy) {
  pin_we = (gpio_num_t) we, pin_wy = (gpio_num_t) wy;
  gpio_reset_pin(pin_wy);
  gpio_set_level(pin_wy, 1);  // spoczynek: linia nisko (U1 świeci)
  gpio_set_direction(pin_wy, GPIO_MODE_OUTPUT);
  gpio_reset_pin(pin_we);
  gpio_set_direction(pin_we, GPIO_MODE_INPUT);
  gpio_set_pull_mode(pin_we, GPIO_PULLDOWN_ONLY);  // bez adaptera pin nie łapie zakłóceń
  gpio_set_intr_type(pin_we, GPIO_INTR_ANYEDGE);
  gpio_install_isr_service(0);  // zwykle już zainstalowane przez ESPHome
  gpio_isr_handler_add(pin_we, przerwanie, nullptr);
  lacze.nastepne = millis() + 3000;
}
// zbocza liczone od początku ramki: chwilowe zajęcie procesora nie przesuwa następnych bitów
inline void nadaj(uint32_t r) {  // 34 ms
  int64_t t = esp_timer_get_time();
  const auto pol = [&](bool aktywny) {
    gpio_set_level(pin_wy, !aktywny);
    t += 500;
    while (esp_timer_get_time() < t) {}
  };
  const auto bit = [&](bool b) { pol(b), pol(!b); };
  bit(true);
  for (int i = 31; i >= 0; i--) bit(r >> i & 1);
  bit(true);
  gpio_set_level(pin_wy, 1);
}
}  // namespace ot
#endif

#ifdef USE_ESP8266
#include <Arduino.h>
namespace ot {
inline Lacze lacze;
inline uint8_t pin_we, pin_wy;
inline void IRAM_ATTR przerwanie() { lacze.odb.zbocze(digitalRead(pin_we), micros()); }
inline void start(uint8_t we, uint8_t wy) {
  pin_we = we, pin_wy = wy;
  pinMode(we, INPUT);
  digitalWrite(wy, HIGH);  // spoczynek: linia nisko (U1 świeci)
  pinMode(wy, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(we), przerwanie, CHANGE);
  lacze.nastepne = millis() + 3000;
}
inline void nadaj_bit(bool b) {  // 1 = najpierw stan aktywny (linia wysoko)
  digitalWrite(pin_wy, b ? LOW : HIGH);
  delayMicroseconds(500);
  digitalWrite(pin_wy, b ? HIGH : LOW);
  delayMicroseconds(500);
}
inline void nadaj(uint32_t r) {  // 34 ms
  nadaj_bit(true);
  for (int i = 31; i >= 0; i--) nadaj_bit(r >> i & 1);
  nadaj_bit(true);
  digitalWrite(pin_wy, HIGH);
}
}  // namespace ot
#endif

#if defined(USE_ESP8266) || defined(USE_ESP32)
namespace ot {
inline Ekranik ekranik;
// w interval 10 ms; true = nowy wynik
inline bool obsluz() {
  const uint32_t ms = millis();
  if (lacze.sprawdz(ms)) return true;
  if (lacze.pora(ms)) {
    nadaj(lacze.nastepne_pytanie(ms));
    lacze.odb.czekaj();
    lacze.wyslano(millis());
  }
  return false;
}
}  // namespace ot
#endif
