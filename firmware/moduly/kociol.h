// =====================================================================
//  Kocioł 2,8" - liczenie spalonego węgla (na bazie KolajTool 3,5" v0.16)
//
//  Wejście podajnika (wejscia.h): ile czasu pracował i ile razy się załączył.
//  Spalony węgiel:  liczba załączeń x gramy na załączenie (metoda "impulsy")
//              albo czas pracy [s] x wydajność [g/s]      (metoda "czas")
//
//  Wszystko trzymane w jednej strukturze KocStan, zapisywanej do flash
//  co 5 minut, gdy coś się zmieniło, i przed restartem.
//  Doba pieca zaczyna się o dzien_od (5:00): dzień 5-20, a potem cała noc
//  20-5 bez dzielenia o północy. Noc należy do dnia, w którym się zaczęła.
//  Pompa CO liczy "dziś" tak samo.
// =====================================================================
#pragma once
#include <cmath>
#include <cstring>
#include <ctime>
#include <functional>
#include <string>
#include "jezyk.h"
#include "esp_system.h"
#include "nvs.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"
#include "dziennik.h"
#include "historia.h"
#include "pamiec.h"
#include "wejscia.h"

namespace kolaj {

using pogoda::Kat;
using pogoda::K_INFO;
using pogoda::K_OK;
using pogoda::K_UWAGA;
using pogoda::K_ALARM;
using pogoda::K_CYKL;

static const char *const TAG_K = "kociol";
static const int KOC_DNI = 35;      // historia dobowa
static const int KOC_ZAL = 10;      // zapamiętane załadunki
static const uint32_t KOC_MAGIC = 0x4B4F4331;  // "KOC1"

struct KocZaladunek {
  uint32_t ts;      // kiedy (0 = pusty wpis)
  float kg;         // ile załadowano
  float zostalo;    // ile z tego jeszcze w zasobniku (spalanie od najstarszego)
};

struct KocLicznik {
  uint32_t od;      // od kiedy liczy (0 = od zawsze)
  float kg;
  uint32_t sek;
  uint32_t imp;
};

struct KocStan {
  uint32_t magic;
  int32_t dzien;                 // numer bieżącego dnia (dni od 1970, czas lokalny)
  float godz_kg[2][24];          // [0] dziś, [1] wczoraj - kg w każdej godzinie
  float dni_kg[KOC_DNI];         // kg w dniu (indeks: nr dnia % KOC_DNI)
  float dni_noc[KOC_DNI];        // w tym w nocy
  uint32_t dni_sek[KOC_DNI];     // czas pracy podajnika w dniu
  uint32_t dni_imp[KOC_DNI];     // załączenia podajnika w dniu
  int32_t dni_nr[KOC_DNI];       // który dzień siedzi w danym miejscu
  float zasobnik_kg;             // stan zasobnika; od v0.60 ujemny = tyle spalono po obliczeniowym zerze
  float popiol_wegiel_kg;        // węgiel spalony od opróżnienia popielnika
  uint32_t popiol_od;            // kiedy opróżniono popielnik
  KocZaladunek zal[KOC_ZAL];     // [0] = najnowszy
  KocLicznik licz[3];            // 0: licznik A, 1: licznik B, 2: całkowity
  uint32_t ost_start;            // ostatnie załączenie podajnika (timestamp)
  float ost_sek;                 // ile wtedy pracował
  uint8_t alarm_zas;             // zgłoszony alarm zasobnika (żeby nie powtarzać)
  uint8_t alarm_pop;             // zgłoszony alarm popielnika
  uint8_t pusty_zgloszony;
  uint8_t rez;
};

// Godzina po godzinie z ostatnich 8 dni (wykresy 24h / 3d / 7d). Osobny zapis w pamięci,
// więc KocStan pozostaje bez zmian. Numer godziny = dni od 1970 * 24 + godzina czasu lokalnego.
static const int KOC_GODZ = 192;
static const uint16_t KOC_BRAK = 0xFFFF;  // moduł wtedy nie działał
static const uint32_t KOC_GODZ_MAGIC = 0x474F4431;  // "GOD1"
struct KocGodziny {
  uint32_t magic;
  int32_t ost;                  // numer ostatniej (bieżącej) godziny, 0 = pusto
  uint16_t dg[KOC_GODZ];       // węgiel w 0,1 g (KOC_BRAK = brak danych)
  uint16_t pompa[KOC_GODZ];     // praca pompy CO, s
  uint8_t imp[KOC_GODZ];        // załączenia podajnika
};

// Tryby pieca rozpoznawane po przerwach między załączeniami podajnika:
//   przerwa > podtrz_min = podtrzymanie (pojedyncze podania), krótsza = praca ciągła,
//   dłuższa niż stoi_min = piec stoi (nie wchodzi do średnich).
enum Tryb : uint8_t { T_BRAK, T_PALI, T_PODTRZYMUJE, T_STOI };
struct TrybDnia {
  int32_t nr;       // dzień jak w KocStan
  uint32_t sek[2];  // [0] praca ciągła, [1] podtrzymanie
  float kg[2];
};
static const uint32_t KOC_DOD_MAGIC = 0x444F4431;  // "DOD1"
struct KocDod {
  uint32_t magic;
  // kalibracja z zasypu: ile zasypano i ile razy ruszył podajnik od pustego zasobnika
  uint32_t cal_od;
  float cal_kg;
  uint32_t cal_imp, cal_sek;
  uint8_t ost_tryb;
  uint32_t tryb_od;
  TrybDnia dni[KOC_DNI];
};

// Ustawienia - kopiowane z encji ESPHome (number/select/switch) przez skrypt koc_ustawienia
struct KocUst {
  float g_s = 10.0f;          // wydajność podajnika g/s
  float g_imp = 30.0f;        // gramy na jedno załączenie
  int metoda = 1;             // 0 czas pracy, 1 impulsy
  int dzien_od = 6, dzien_do = 22;
  int dni_prognozy = 3;
  float alarm_dni = 1;        // alarm, gdy węgla zostało na mniej dni
  int podtrz_min = 9;         // przerwa między podaniami dłuższa = podtrzymanie
  int stoi_min = 60;          // tyle minut bez podania = piec stoi + ostrzeżenie (0 = bez ostrzeżenia)
  float zgasl_temp = 40;      // "piec zgasł": woda poniżej i dalej stygnie (0 = wyłączone)
  float worek_zl = 0, worek_kg = 25;
  float zasobnik_poj = 150;
  float popiel_poj = 15;
  float popiol_proc = 8;      // ile % masy węgla zostaje jako popiół
  int ds_woda = -1, ds_powrot = -1;  // numery czujników DS18B20 (do pliku CSV)
};

// dni od 1970-01-01 dla daty kalendarzowej (H. Hinnant, days_from_civil)
inline int32_t dni_od_1970(int y, unsigned m, unsigned d) {
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned) (y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (int32_t) doe - 719468;
}

inline std::string koc_kg(float kg) {
  if (std::isnan(kg)) return "--";
  if (fabsf(kg) < 10) return esphome::str_sprintf("%.2f kg", kg);
  if (fabsf(kg) < 100) return esphome::str_sprintf("%.1f kg", kg);
  return esphome::str_sprintf("%.0f kg", kg);
}

inline std::string koc_czas_pracy(uint32_t sek) {
  if (sek < 60) return esphome::str_sprintf("%u s", (unsigned) sek);
  if (sek < 3600) return esphome::str_sprintf("%u min %02u s", (unsigned) (sek / 60), (unsigned) (sek % 60));
  return esphome::str_sprintf("%u h %02u min", (unsigned) (sek / 3600), (unsigned) (sek / 60 % 60));
}

inline std::string koc_data(time_t t, bool z_godzina = true) {
  static const char *const DNI[7] = {"nd", "pn", "wt", "sr", "cz", "pt", "sb"};
  if (t <= 0) return "--";
  struct tm a;
  localtime_r(&t, &a);
  if (z_godzina)
    return esphome::str_sprintf("%s %02d.%02d %02d:%02d", TL(DNI[a.tm_wday]), a.tm_mday, a.tm_mon + 1, a.tm_hour, a.tm_min);
  return esphome::str_sprintf("%s %02d.%02d", TL(DNI[a.tm_wday]), a.tm_mday, a.tm_mon + 1);
}
struct KocDane {
  KocStan s;
  KocGodziny g;
  KocDod d;
};
static const KocDane KOC_PUSTY{};

class Kociol {
 public:
  // v0.42: liczniki i godziny (ok. 3 kB) tylko w module kotła albo tam, gdzie widać jego dane;
  // poza tym s, g, d wskazują same zera we flashu, których nie wolno zmieniać (najpierw przydziel)
  KocStan *s = const_cast<KocStan *>(&KOC_PUSTY.s);
  KocGodziny *g = const_cast<KocGodziny *>(&KOC_PUSTY.g);
  KocDod *d = const_cast<KocDod *>(&KOC_PUSTY.d);
  bool sa_dane() const { return s != &KOC_PUSTY.s; }
  bool przydziel() {
    if (sa_dane()) return true;
    auto *x = (KocDane *) calloc(1, sizeof(KocDane));
    if (!x) {
      ESP_LOGE(TAG_K, "Brak pamieci na dane kotla");
      return false;
    }
    s = &x->s, g = &x->g, d = &x->d;
    s->magic = KOC_MAGIC;
    return true;
  }
  void zwolnij() {
    if (!sa_dane()) return;
    free(s);  // s jest początkiem KocDane
    s = const_cast<KocStan *>(&KOC_PUSTY.s);
    g = const_cast<KocGodziny *>(&KOC_PUSTY.g);
    d = const_cast<KocDod *>(&KOC_PUSTY.d);
  }
  float woda = NAN, woda_trend = NAN;  // temperatura wody i jej zmiana na godzinę (z YAML)
  bool zgasl = false, nie_rusza = false;  // ostrzeżenia
  KocUst ust;
  bool aktywny = false;          // podajnik pracuje teraz
  bool tylko_podglad = false;    // moduł pokazuje dane innego modułu (synchro.h) - nic nie liczy i nie zapisuje
  bool czas_ok = false;
  time_t teraz = 0;
  bool zmiana = false;           // dla odświeżenia ekranu
  std::function<void()> odswiez; // ustawiane z YAML: odświeżenie ekranów kotła
  std::function<void(Kat, const std::string &)> log;  // wpis do dziennika
  // kalibracja: czas pracy podajnika zmierzony w trakcie (ten węgiel nie jest liczony jako spalony)
  bool kalibracja = false;
  uint32_t kal_ms = 0, kal_imp = 0;
  float kal_gram = 500;
  uint8_t kal_zapis = 0;  // wynik przycisku "Zapisz wynik": 1 = zapisany, 2 = nie było czego zapisać

  // razem_kg / razem_imp: licznik "od początku" przejęty ze starego programu (tylko pierwszy start)
  void init(float razem_kg = 0, uint32_t razem_imp = 0) {
    if (!przydziel()) return;
    nvs_handle_t h;
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_koc", NVS_READONLY, &h) == ESP_OK) {
      size_t rozm = sizeof(KocStan);
      ok = nvs_get_blob(h, "stan", s, &rozm) == ESP_OK && rozm == sizeof(KocStan) && s->magic == KOC_MAGIC;
      rozm = sizeof(KocGodziny);
      if (nvs_get_blob(h, "godz", g, &rozm) != ESP_OK || rozm != sizeof(KocGodziny) || g->magic != KOC_GODZ_MAGIC) g->magic = 0;
      rozm = sizeof(KocDod);
      if (nvs_get_blob(h, "dod", d, &rozm) != ESP_OK || rozm != sizeof(KocDod) || d->magic != KOC_DOD_MAGIC) d->magic = 0;
      nvs_close(h);
    }
    if (g->magic != KOC_GODZ_MAGIC) {
      memset(g, 0, sizeof(*g));
      memset(g->dg, 0xFF, sizeof(g->dg));
      g->magic = KOC_GODZ_MAGIC;
    }
    if (!ok) {
      memset(s, 0, sizeof(*s));
      s->magic = KOC_MAGIC;
      s->licz[2].kg = razem_kg;
      s->licz[2].imp = razem_imp;
      brudne_ = true;
      ESP_LOGI(TAG_K, "Nowy stan kotla");
    } else {
      ESP_LOGI(TAG_K, "Wczytano stan kotla: zasobnik %.1f kg", s->zasobnik_kg);
    }
    if (d->magic != KOC_DOD_MAGIC) {
      memset(d, 0, sizeof(*d));
      d->magic = KOC_DOD_MAGIC;
      nowe_dod_ = true;
      brudne_ = true;
    }
  }

  void zapisz(bool wymus = false) {
    if ((!brudne_ && !wymus) || tylko_podglad || !sa_dane()) return;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_koc", NVS_READWRITE, &h) != ESP_OK) return;
    esp_err_t e = nvs_set_blob(h, "stan", s, sizeof(*s));
    if (e == ESP_OK) e = nvs_set_blob(h, "godz", g, sizeof(*g));
    if (e == ESP_OK) e = nvs_set_blob(h, "dod", d, sizeof(*d));
    nvs_commit(h);
    nvs_close(h);
    if (e != ESP_OK) {
      ESP_LOGW(TAG_K, "Stan kotla nie zapisany: %s", esp_err_to_name(e));
      return;
    }
    brudne_ = false;
    ESP_LOGD(TAG_K, "Zapisano stan kotla");
  }

  // ---- zdarzenie z wejścia podajnika (wejscia.h) ----
  void zdarzenie(bool praca, bool licz, uint32_t ms) {
    if (!sa_dane()) return;
    if (praca && !aktywny) start_(ms, licz);
    if (!praca && aktywny) stop_(ms);
  }

  // ---- co sekundę ----
  void tick(time_t t, bool t_ok, uint32_t ms) {
    teraz = t;
    czas_ok = t_ok;
    if (!sa_dane()) return;
    if (t_ok) {
      nowa_godzina_();
      if (zalegle_kg_ > 0 || zalegle_sek_ > 0) {  // spalone przed synchronizacją zegara
        do_godzin_(zalegle_kg_, zalegle_sek_, zalegle_imp_);
        zalegle_kg_ = 0;
        zalegle_sek_ = 0;
        zalegle_imp_ = 0;
      }
    }
    // długa praca: co 30 s dopisujemy kawałek, żeby na ekranie było widać na bieżąco
    if (aktywny && (int32_t) (ms - seg_od_) >= 30000) {
      uint32_t d = ms - seg_od_;
      seg_od_ = ms;
      dodaj_czas_(d);
    }
    if (nowe_dod_) {  // pierwszy start tej wersji: pomiar zasypu od ostatniego załadunku
      nowe_dod_ = false;
      if (s->zal[0].kg > 0 && s->zasobnik_kg <= s->zal[0].kg && ust.g_imp > 0) {
        d->cal_od = s->zal[0].ts;
        d->cal_kg = s->zal[0].kg;
        d->cal_imp = (uint32_t) lroundf((s->zal[0].kg - s->zasobnik_kg) * 1000.0f / ust.g_imp);
      }
    }
    tryb_teraz_();
    alarmy_();
    if (++licz_zapis_ >= 300) {  // 5 min
      licz_zapis_ = 0;
      zapisz();
    }
  }

  // co sekundę, gdy pompa CO pracuje
  void pompa_sekunda() {
    if (!g->ost || !czas_ok || !sa_dane()) return;
    uint16_t &p = g->pompa[g->ost % KOC_GODZ];
    if (p < 3600) p++;
    brudne_ = true;
  }

  // ---- zapytania ----
  bool noc(int godz) const {
    return !(ust.dzien_od <= ust.dzien_do ? (godz >= ust.dzien_od && godz < ust.dzien_do)
                                          : (godz >= ust.dzien_od || godz < ust.dzien_do));
  }
  // czy godzina o danym numerze jest w pamięci; miejsce w tablicach = nr % KOC_GODZ
  bool jest_godzina(int32_t nr) const {
    return nr > 0 && nr <= g->ost && nr > g->ost - KOC_GODZ && g->dg[nr % KOC_GODZ] != KOC_BRAK;
  }
  float kg_godziny(int32_t nr) const { return jest_godzina(nr) ? g->dg[nr % KOC_GODZ] / 10000.0f : 0.0f; }
  int32_t dzis() const { return s->dzien; }
  float kg_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s->dni_nr[i] == d ? s->dni_kg[i] : 0.0f;
  }
  float noc_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s->dni_nr[i] == d ? s->dni_noc[i] : 0.0f;
  }
  bool jest_dzien(int32_t d) const { return s->dni_nr[((d % KOC_DNI) + KOC_DNI) % KOC_DNI] == d && d != 0; }
  uint32_t sek_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s->dni_nr[i] == d ? s->dni_sek[i] : 0;
  }
  uint32_t imp_dnia(int32_t d) const {
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    return s->dni_nr[i] == d ? s->dni_imp[i] : 0;
  }
  float dzis_kg() const { return kg_dnia(s->dzien) + zalegle_kg_; }
  float dzis_kg_zapisane() const { return kg_dnia(s->dzien); }  // bez zaległych, jak w suma_dni
  float dzis_noc() const { return noc_dnia(s->dzien); }
  float dzis_dzien() const { return std::max(0.0f, dzis_kg() - dzis_noc()); }
  float suma_noc(int n) const {
    float x = 0;
    for (int i = 0; i < n; i++) x += noc_dnia(s->dzien - i);
    return x;
  }
  int dzien_miesiaca() const {  // dla doby pieca (przed 5:00 jeszcze poprzedni dzień)
    time_t t = (time_t) s->dzien * 86400;
    struct tm a;
    gmtime_r(&t, &a);
    return a.tm_mday;
  }
  // noc, która trwa, a w dzień - ostatnia zakończona; NAN = brak danych
  bool teraz_noc() const {
    struct tm a;
    localtime_r(&teraz, &a);
    return noc(a.tm_hour);
  }
  float ostatnia_noc() const {
    if (!czas_ok) return NAN;
    if (teraz_noc()) return dzis_noc();
    return jest_dzien(s->dzien - 1) ? noc_dnia(s->dzien - 1) : NAN;
  }
  // suma z n ostatnich dni: t = 0 praca ciągła, 1 podtrzymanie
  void tryb_dni(int n, int t, uint32_t &sek, float &kg) const {
    sek = 0;
    kg = 0;
    for (const auto &x : d->dni)
      if (x.nr > s->dzien - n && x.nr <= s->dzien && x.nr > 0) {
        sek += x.sek[t];
        kg += x.kg[t];
      }
  }
  float tryb_kg_h(int n, int t) const {
    uint32_t sek;
    float kg;
    tryb_dni(n, t, sek, kg);
    return sek < 60 ? NAN : kg / sek * 3600.0f;
  }
  Tryb tryb() const { return (Tryb) d->ost_tryb; }
  uint32_t od_podania() const {  // sekundy od ostatniego załączenia podajnika
    return czas_ok && s->ost_start && (uint32_t) teraz > s->ost_start ? (uint32_t) teraz - s->ost_start : 0;
  }
  float zl(float kg) const { return ust.worek_zl > 0 && ust.worek_kg > 0 ? kg * ust.worek_zl / ust.worek_kg : NAN; }
  // v0.31: świeżo wgrany moduł bez zasypu i bez ruchu podajnika - to jeszcze nie jest sterownik kotła
  bool nieuzywany() const {
    if (s->zasobnik_kg > 0 || s->licz[2].kg > 0 || s->licz[2].imp > 0) return false;
    for (const auto &z : s->zal)
      if (z.kg > 0) return false;
    return true;
  }
  bool malo_wegla() const {
    if (ust.alarm_dni <= 0 || nieuzywany()) return false;
    float x = dni_do_konca();
    // zgłoszony alarm kończy się dopiero 0,2 dnia powyżej progu, żeby nie migał
    return std::isnan(x) ? s->zasobnik_kg < 5 : x < ust.alarm_dni + (s->alarm_zas ? 0.2f : 0);
  }
  float wczoraj_kg() const { return kg_dnia(s->dzien - 1); }
  float suma_dni(int n) const {  // ostatnie n dni łącznie z dzisiejszym
    float x = 0;
    for (int i = 0; i < n; i++) x += kg_dnia(s->dzien - i);
    return x;
  }
  float miesiac_kg() const {
    if (!czas_ok) return NAN;
    return suma_dni(dzien_miesiaca());
  }
  // średnie dobowe spalanie: z ostatnich N pełnych dni z danymi,
  // a gdy ich brak - z ostatnich pełnych godzin przeliczone na dobę (po min. 12 h)
  float srednia() const {
    float x = 0;
    int n = 0;
    for (int i = 1; i <= KOC_DNI - 1 && n < ust.dni_prognozy; i++) {
      if (!jest_dzien(s->dzien - i)) continue;
      x += kg_dnia(s->dzien - i);
      n++;
    }
    if (n > 0) return x / n;
    if (!czas_ok) return NAN;
    int godz = 0;
    for (int32_t i = g->ost - 48; i < g->ost; i++)
      if (jest_godzina(i)) {
        x += kg_godziny(i);
        godz++;
      }
    return godz < 12 || x <= 0 ? NAN : x / godz * 24.0f;
  }
  int dni_sredniej() const {
    int n = 0;
    for (int i = 1; i <= KOC_DNI - 1 && n < ust.dni_prognozy; i++)
      if (jest_dzien(s->dzien - i)) n++;
    return n;
  }
  float dni_do_konca() const {
    float sr = srednia();
    if (std::isnan(sr) || sr <= 0.05f) return NAN;
    return std::max(0.0f, s->zasobnik_kg) / sr;
  }
  time_t nastepny_zaladunek() const {
    float d = dni_do_konca();
    if (std::isnan(d) || !czas_ok) return 0;
    return teraz + (time_t) (d * 86400.0f);
  }
  float popiol_kg() const { return s->popiol_wegiel_kg * ust.popiol_proc / 100.0f; }
  uint32_t dzis_sek() const { return sek_dnia(s->dzien); }
  uint32_t dzis_imp() const { return imp_dnia(s->dzien); }

  // ---- akcje ----
  // minus = węgiel wsypano wcześniej, niż go wpisano: to, co podajnik zdążył już podać, odejmuje się od zasypu
  void zaladuj(float kg, bool minus = false) {
    if (kg <= 0 || kg > 2000 || tylko_podglad || !sa_dane()) return;
    for (int i = KOC_ZAL - 1; i > 0; i--) s->zal[i] = s->zal[i - 1];
    s->zal[0].ts = czas_ok ? (uint32_t) teraz : 0;
    s->zal[0].kg = kg;
    const float stan = po_zasypie(kg, minus);
    s->zal[0].zostalo = std::max(0.0f, std::min(kg, stan));
    s->zasobnik_kg = stan;
    s->pusty_zgloszony = 0;
    if (d->cal_od) d->cal_kg += kg;
    zmien_();
    zapisz(true);
    loguj_(K_OK, TL("Zaladunek ") + koc_kg(kg) + TL(" - w zasobniku ") + koc_kg(s->zasobnik_kg));
  }

  // stan po dosypaniu; bez "minus" ujemny stan nie przechodzi na nowy węgiel
  float po_zasypie(float kg, bool minus = false) const { return (minus ? s->zasobnik_kg : std::max(0.0f, s->zasobnik_kg)) + kg; }

  // Kalibracja z zasypu: zasobnik jest właśnie pusty. Wynik = wszystko, co zasypano od
  // poprzedniego pustego zasobnika, przez liczbę załączeń (albo sekundy pracy) podajnika.
  // Zwraca nową wydajność albo NAN (za mało danych - pomiar tylko się zaczyna).
  float zasyp_wynik() const {
    if (d->cal_kg <= 0) return NAN;
    if (ust.metoda == 1) return d->cal_imp < 100 ? NAN : d->cal_kg * 1000.0f / d->cal_imp;
    return d->cal_sek < 600 ? NAN : d->cal_kg * 1000.0f / d->cal_sek;
  }
  float zasobnik_pusty() {
    if (tylko_podglad || !sa_dane()) return NAN;
    float w = zasyp_wynik();
    if (!std::isnan(w))
      loguj_(K_OK, esphome::str_sprintf("Kalibracja z zasypu: %.0f kg / %u zal. = %.1f %s", d->cal_kg, (unsigned) d->cal_imp, w,
                                        ust.metoda == 1 ? TL("g na zalaczenie") : "g/s"));
    else
      loguj_(K_INFO, TL("Zasobnik pusty - poczatek pomiaru zasypu"));
    d->cal_od = czas_ok ? (uint32_t) teraz : 1;
    d->cal_kg = 0;
    d->cal_imp = d->cal_sek = 0;
    ustaw_stan(0);
    return w;
  }

  // korekta: wpisany faktyczny stan zasobnika
  void ustaw_stan(float kg) {
    if (kg < 0 || tylko_podglad || !sa_dane()) return;
    float suma = 0;
    for (auto &z : s->zal) suma += z.zostalo;
    zuzyj_z_zaladunkow_(suma - kg);
    s->zasobnik_kg = kg;
    s->pusty_zgloszony = 0;
    zmien_();
    zapisz(true);
    loguj_(K_INFO, TL("Korekta stanu zasobnika: ") + koc_kg(kg));
  }

  void usun_zaladunek(int i) {
    if (i < 0 || i >= KOC_ZAL || s->zal[i].kg <= 0 || tylko_podglad || !sa_dane()) return;
    KocZaladunek z = s->zal[i];
    if (z.ts >= d->cal_od) d->cal_kg = std::max(0.0f, d->cal_kg - z.kg);
    s->zasobnik_kg -= z.zostalo;
    for (int j = i; j < KOC_ZAL - 1; j++) s->zal[j] = s->zal[j + 1];
    memset(&s->zal[KOC_ZAL - 1], 0, sizeof(KocZaladunek));
    zmien_();
    zapisz(true);
    loguj_(K_UWAGA, TL("Usunieto zaladunek ") + (z.ts ? koc_data(z.ts) : std::string("")) + " " + koc_kg(z.kg) +
                        TL(" (zostalo ") + koc_kg(z.zostalo) + ")");
  }

  // zważony popiół -> wyliczamy % popiołu z węgla spalonego od ostatniego opróżnienia
  // zwraca nowy % albo NAN, gdy za mało danych
  float popiol_zwazony(float kg) {
    if (tylko_podglad || !sa_dane()) return NAN;
    float wynik = NAN;
    if (s->popiol_wegiel_kg >= 5 && kg > 0) {
      wynik = std::min(40.0f, std::max(0.5f, kg / s->popiol_wegiel_kg * 100.0f));
      loguj_(K_OK, esphome::str_sprintf("Popiol zwazony: %.1f kg z %.0f kg wegla = %.1f%%", kg, s->popiol_wegiel_kg, wynik));
    } else {
      loguj_(K_INFO, esphome::str_sprintf("Popiol zwazony: %.1f kg (za malo wegla od oproznienia, %% bez zmian)", kg));
    }
    s->popiol_wegiel_kg = 0;
    s->popiol_od = czas_ok ? (uint32_t) teraz : 0;
    s->alarm_pop = 0;
    zmien_();
    zapisz(true);
    return wynik;
  }

  void popiol_oprozniony() {
    if (tylko_podglad || !sa_dane()) return;
    loguj_(K_INFO, TL("Popielnik oprozniony (szacowano ") + koc_kg(popiol_kg()) + ")");
    s->popiol_wegiel_kg = 0;
    s->popiol_od = czas_ok ? (uint32_t) teraz : 0;
    s->alarm_pop = 0;
    zmien_();
    zapisz(true);
  }

  void reset_licznika(int i) {
    if (i < 0 || i > 2 || tylko_podglad || !sa_dane()) return;
    static const char *const N[3] = {"A", "B", "calkowity"};
    loguj_(K_INFO, std::string(TL("Reset licznika ")) + TL(N[i]) + TL(" (bylo ") + koc_kg(s->licz[i].kg) + ")");
    s->licz[i].od = czas_ok ? (uint32_t) teraz : 0;
    s->licz[i].kg = 0;
    s->licz[i].sek = 0;
    s->licz[i].imp = 0;
    zmien_();
    zapisz(true);
  }

  // kasuje statystyki spalania (dni, godziny) - zasobnik, załadunki i liczniki zostają
  void reset_statystyk() {
    if (tylko_podglad || !sa_dane()) return;
    memset(g, 0, sizeof(*g));
    memset(g->dg, 0xFF, sizeof(g->dg));
    g->magic = KOC_GODZ_MAGIC;
    memset(d->dni, 0, sizeof(d->dni));
    memset(s->godz_kg, 0, sizeof(s->godz_kg));
    memset(s->dni_kg, 0, sizeof(s->dni_kg));
    memset(s->dni_noc, 0, sizeof(s->dni_noc));
    memset(s->dni_sek, 0, sizeof(s->dni_sek));
    memset(s->dni_imp, 0, sizeof(s->dni_imp));
    memset(s->dni_nr, 0, sizeof(s->dni_nr));
    s->dzien = 0;
    if (czas_ok) nowa_godzina_();
    zmien_();
    zapisz(true);
    loguj_(K_UWAGA, TL("Statystyki spalania wyzerowane"));
  }

  void kal_start() {
    if (tylko_podglad || !sa_dane()) return;
    kalibracja = true;
    kal_ms = 0;
    kal_imp = 0;
    kal_zapis = 0;
    loguj_(K_INFO, TL("Kalibracja podajnika: start (wegiel nie jest liczony)"));
    zmien_();
  }
  void kal_stop() {
    if (aktywny) {  // domknij trwający kawałek
      uint32_t ms = esphome::millis();
      kal_ms += ms - seg_od_;
      seg_od_ = ms;
    }
    kalibracja = false;
    zmien_();
  }
  uint32_t kal_ms_teraz() const { return kal_ms + ((kalibracja && aktywny) ? esphome::millis() - seg_od_ : 0); }
  // nowa wydajność: g/s (metoda "czas") albo g na załączenie (metoda "impulsy"); NAN = za mało danych
  float kal_wynik() const {
    if (kal_gram <= 0) return NAN;
    if (ust.metoda == 1) return kal_imp > 0 ? kal_gram / kal_imp : NAN;
    uint32_t ms = kal_ms_teraz();
    return ms < 5000 ? NAN : kal_gram / (ms / 1000.0f);
  }

 private:
  bool brudne_ = false, nowe_dod_ = false, pierwsze_ = true;
  uint32_t podanie_ms_ = 0;      // poprzednie załączenie (0 = nieznane, np. po restarcie)
  float podanie_kg_ = 0;         // węgiel od tamtej chwili
  int zgasl_s_ = 0;
  int licz_zapis_ = 0;
  uint32_t seg_od_ = 0, start_ms_ = 0;
  float zalegle_kg_ = 0;
  uint32_t zalegle_sek_ = 0, zalegle_imp_ = 0;
  float sek_ulamek_ = 0;

  void zmien_() {
    brudne_ = true;
    zmiana = true;
  }
  void loguj_(Kat k, const std::string &t) {
    ESP_LOGI(TAG_K, "%s", t.c_str());
    if (log) log(k, t);
  }

  void start_(uint32_t od_ms, bool licz) {
    aktywny = true;
    start_ms_ = od_ms;
    seg_od_ = od_ms;
    zmiana = true;
    if (!licz) return;
    if (!kalibracja) podanie_(od_ms);
    else podanie_ms_ = 0, pierwsze_ = false;
    s->ost_start = czas_ok ? (uint32_t) teraz : 0;
    if (kalibracja) {
      kal_imp++;
      return;
    }
    float kg = ust.metoda == 1 ? ust.g_imp / 1000.0f : 0.0f;
    dodaj_(kg, 0, 1);
  }

  // zamknięcie odcinka od poprzedniego podania: do której średniej należy
  void podanie_(uint32_t ms) {
    uint32_t dt = podanie_ms_ ? ms - podanie_ms_ : 0;
    float kg = podanie_kg_;
    // pierwsze podanie po planowym restarcie (aktualizacja): przerwa liczona od zapisanej godziny
    if (pierwsze_ && !dt && czas_ok && s->ost_start && (uint32_t) teraz > s->ost_start && ust.metoda == 1 &&
        esp_reset_reason() == ESP_RST_SW) {
      dt = std::min<uint32_t>((uint32_t) teraz - s->ost_start, 86400) * 1000u;
      kg = ust.g_imp / 1000.0f;
    }
    pierwsze_ = false;
    podanie_ms_ = ms ? ms : 1;
    podanie_kg_ = 0;
    if (dt == 0 || !czas_ok || dt > (uint32_t) stoi_() * 60000u) {
      if (dt || d->ost_tryb == T_STOI || d->ost_tryb == T_BRAK) ustaw_tryb_(T_PODTRZYMUJE, teraz);
      return;
    }
    int t = dt > (uint32_t) ust.podtrz_min * 60000u ? 1 : 0;
    TrybDnia &x = d->dni[((s->dzien % KOC_DNI) + KOC_DNI) % KOC_DNI];
    if (x.nr != s->dzien) {
      memset(&x, 0, sizeof(x));
      x.nr = s->dzien;
    }
    x.sek[t] += (dt + 500) / 1000;
    x.kg[t] += kg;
    ustaw_tryb_(t ? T_PODTRZYMUJE : T_PALI, teraz - dt / 1000);
  }
  int stoi_() const { return std::max(ust.stoi_min > 0 ? ust.stoi_min : 60, ust.podtrz_min + 1); }
  void ustaw_tryb_(Tryb t, time_t od) {
    if (d->ost_tryb == t) return;
    d->ost_tryb = t;
    d->tryb_od = czas_ok ? (uint32_t) od : 0;
    ESP_LOGI(TAG_K, "Tryb: %s", t == T_PALI ? "pali" : t == T_PODTRZYMUJE ? "podtrzymuje" : "stoi");
    zmien_();
  }
  // cisza podajnika sama zmienia tryb: pali -> podtrzymuje -> stoi
  void tryb_teraz_() {
    uint32_t x = od_podania();
    if (!x || aktywny) return;
    if (x > (uint32_t) stoi_() * 60) ustaw_tryb_(T_STOI, s->ost_start);
    else if (x > (uint32_t) ust.podtrz_min * 60 && d->ost_tryb != T_STOI) ustaw_tryb_(T_PODTRZYMUJE, s->ost_start);
  }

  void stop_(uint32_t do_ms) {
    aktywny = false;
    uint32_t d = do_ms > seg_od_ ? do_ms - seg_od_ : 0;
    s->ost_sek = (do_ms - start_ms_) / 1000.0f;
    dodaj_czas_(d);
    zmiana = true;
  }

  void dodaj_czas_(uint32_t ms) {
    if (kalibracja) {
      kal_ms += ms;
      return;
    }
    float sek = ms / 1000.0f + sek_ulamek_;
    uint32_t cale = (uint32_t) sek;
    sek_ulamek_ = sek - cale;
    float kg = ust.metoda == 0 ? (ms / 1000.0f) * ust.g_s / 1000.0f : 0.0f;
    dodaj_(kg, cale, 0);
  }

  void dodaj_(float kg, uint32_t sek, uint32_t imp) {
    if (czas_ok) {
      nowa_godzina_();
      do_godzin_(kg, sek, imp);
    } else {
      zalegle_kg_ += kg;
      zalegle_sek_ += sek;
      zalegle_imp_ += imp;
    }
    podanie_kg_ += kg;
    d->cal_imp += imp;
    d->cal_sek += sek;
    if (kg > 0) {
      s->zasobnik_kg -= kg;
      if (s->zasobnik_kg < 0 && !s->pusty_zgloszony) {
        s->pusty_zgloszony = 1;
        loguj_(K_UWAGA, TL("Zasobnik pusty wg obliczen - wpisz zaladunek albo popraw wydajnosc podajnika"));
      }
      zuzyj_z_zaladunkow_(kg);
      s->popiol_wegiel_kg += kg;
    }
    for (auto &l : s->licz) {
      l.kg += kg;
      l.sek += sek;
      l.imp += imp;
    }
    zmien_();
  }

  void do_godzin_(float kg, uint32_t sek, uint32_t imp) {
    struct tm a;
    localtime_r(&teraz, &a);
    int i = ((s->dzien % KOC_DNI) + KOC_DNI) % KOC_DNI;
    s->dni_kg[i] += kg;
    if (noc(a.tm_hour)) s->dni_noc[i] += kg;
    int j = g->ost % KOC_GODZ;
    if (g->dg[j] == KOC_BRAK) g->dg[j] = 0;
    g->dg[j] = (uint16_t) std::min<long>(KOC_BRAK - 1, g->dg[j] + lroundf(kg * 10000.0f));
    g->imp[j] = (uint8_t) std::min<uint32_t>(255, g->imp[j] + imp);
    s->dni_sek[i] += sek;
    s->dni_imp[i] += imp;
  }

  // spalanie zabiera węgiel z najstarszego załadunku, który jeszcze coś ma
  void zuzyj_z_zaladunkow_(float kg) {
    for (int i = KOC_ZAL - 1; i >= 0 && kg > 0; i--) {
      KocZaladunek &z = s->zal[i];
      if (z.kg <= 0 || z.zostalo <= 0) continue;
      float w = std::min(kg, z.zostalo);
      z.zostalo -= w;
      kg -= w;
    }
  }

  // przejście do bieżącej godziny (i dnia); godziny, w których moduł nie działał = brak danych
  static int32_t kalendarz_(const struct tm &a) { return dni_od_1970(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday); }
  void nowa_godzina_() {
    nowy_dzien_();
    struct tm a;
    localtime_r(&teraz, &a);
    int32_t nr = kalendarz_(a) * 24 + a.tm_hour;
    if (nr == g->ost || (nr < g->ost && nr >= g->ost - 2)) return;  // cofnięcie o godzinę = zmiana czasu
    if (g->ost == 0) {
      zeruj_godzine_(nr, 0);
    } else {
      if (nr == g->ost + 1) zapisz_godzine_csv_(g->ost);
      int32_t od = nr < g->ost || nr - g->ost > KOC_GODZ ? nr - KOC_GODZ + 1 : g->ost + 1;
      for (int32_t n = od; n < nr; n++) zeruj_godzine_(n, KOC_BRAK);
      zeruj_godzine_(nr, 0);
    }
    g->ost = nr;
    zmien_();
  }
  void zeruj_godzine_(int32_t nr, uint16_t wart) {
    int j = nr % KOC_GODZ;
    g->dg[j] = wart;
    g->pompa[j] = 0;
    g->imp[j] = 0;
  }

  // karta SD: jeden wiersz na każdą pełną godzinę (węgiel, pompa, średnie temperatury)
  void zapisz_godzine_csv_(int32_t nr) {
    if (!pogoda::sd.ok()) return;
    uint32_t ge = teraz / 3600 - 1;  // miniona godzina w numeracji historii temperatur
    time_t t = (time_t) ge * 3600;
    struct tm a;
    localtime_r(&t, &a);
    char data[24];
    strftime(data, sizeof(data), "%Y-%m-%d;%H:00", &a);
    auto l = [](bool ok, float x) { return ok ? esphome::str_sprintf(";%.1f", x) : std::string(";"); };
    auto ds = [&](int i) {
      if (i < 0) return std::string(";");
      auto w = pogoda::historia.zapytaj(pogoda::DS_PIERWSZY + i, ge, ge + 1);
      return l(w.t_ok, w.tavg);
    };
    int j = nr % KOC_GODZ;
    auto d = pogoda::historia.zapytaj(0, ge, ge + 1);
    std::string w = esphome::str_sprintf(";%.3f;%u;%s;%.1f", kg_godziny(nr), (unsigned) g->imp[j], noc(nr % 24) ? "noc" : "dzien",
                                         g->pompa[j] / 60.0f);
    w += ds(ust.ds_woda) + ds(ust.ds_powrot) + l(d.t_ok, d.tavg) + l(d.h_ok, d.havg) +
         esphome::str_sprintf(";%.1f\n", s->zasobnik_kg);
    for (char &c : w)
      if (c == '.') c = ',';  // Excel PL: przecinek dziesiętny
    pogoda::sd.dopisz(std::string(pogoda::SD_KATALOG) + "/kociol_godziny.csv", std::string(data) + w,
                      "data;godzina;spalono kg;zalaczen;pora;pompa min;woda C;powrot C;nawiew C;nawiew wilg %;zasobnik kg\n");
  }

  void nowy_dzien_() {
    struct tm a;
    localtime_r(&teraz, &a);
    int32_t d = kalendarz_(a) - (a.tm_hour < ust.dzien_od ? 1 : 0);  // doba pieca od rana do rana
    if (d == s->dzien || d == s->dzien - 1) return;  // cofnięcie o dzień = zmieniona godzina początku dnia
    int32_t stary = s->dzien;
    if (stary != 0 && jest_dzien(stary)) {
      loguj_(K_CYKL, esphome::str_sprintf("Kociol %s: spalono %s (noc %s), podajnik %s, %u zalaczen",
                                          koc_data(teraz - 86400, false).c_str(), koc_kg(kg_dnia(stary)).c_str(),
                                          koc_kg(noc_dnia(stary)).c_str(), koc_czas_pracy(sek_dnia(stary)).c_str(),
                                          (unsigned) imp_dnia(stary)));
      zapisz_csv_(stary);
    }
    int i = ((d % KOC_DNI) + KOC_DNI) % KOC_DNI;
    s->dni_nr[i] = d;
    s->dni_kg[i] = 0;
    s->dni_noc[i] = 0;
    s->dni_sek[i] = 0;
    s->dni_imp[i] = 0;
    s->dzien = d;
    zmien_();
  }

  void zapisz_csv_(int32_t d) {
    if (!pogoda::sd.ok()) return;
    time_t wczoraj = teraz - 86400;
    struct tm a;
    localtime_r(&wczoraj, &a);
    char data[16];
    strftime(data, sizeof(data), "%Y-%m-%d", &a);
    const TrybDnia &x = this->d->dni[((d % KOC_DNI) + KOC_DNI) % KOC_DNI];
    bool jt = x.nr == d;
    std::string w = esphome::str_sprintf("%.2f;%.2f;%.2f;%u;%u;%.1f", kg_dnia(d), kg_dnia(d) - noc_dnia(d), noc_dnia(d),
                                         (unsigned) sek_dnia(d), (unsigned) imp_dnia(d), s->zasobnik_kg);
    w += esphome::str_sprintf(";%.2f;%.2f;%.2f;%.2f\n", jt ? x.sek[0] / 3600.0f : 0, jt ? x.kg[0] : 0, jt ? x.sek[1] / 3600.0f : 0,
                              jt ? x.kg[1] : 0);
    for (char &c : w)
      if (c == '.') c = ',';  // Excel PL: przecinek dziesiętny
    w = std::string(data) + ";" + w;
    pogoda::sd.dopisz(std::string(pogoda::SD_KATALOG) + "/kociol_dni.csv", w,
                      "data;spalono kg;dzien kg;noc kg;podajnik s;zalaczen;zasobnik kg;praca h;praca kg;podtrzymanie h;podtrzymanie kg\n");
  }

  void alarmy_() {
    bool zas = malo_wegla();
    if (zas && !s->alarm_zas && czas_ok) {
      s->alarm_zas = 1;
      float x = dni_do_konca();
      loguj_(K_ALARM, TL("Malo wegla: ") + koc_kg(s->zasobnik_kg) +
                          (std::isnan(x) ? std::string("") : esphome::str_sprintf(", na %.1f dnia", x)));
      brudne_ = true;
    } else if (!zas && s->alarm_zas) {
      float x = dni_do_konca();
      if (std::isnan(x) || x > ust.alarm_dni + 0.2f) {
        s->alarm_zas = 0;
        brudne_ = true;
      }
    }
    // podajnik długo nie ruszył
    bool dlugo = ust.stoi_min > 0 && !kalibracja && od_podania() > (uint32_t) stoi_() * 60;
    if (dlugo != nie_rusza) {
      nie_rusza = dlugo;
      loguj_(dlugo ? K_ALARM : K_OK,
             dlugo ? TL("Podajnik nie ruszyl od ") + koc_czas_pracy(od_podania()) : std::string(TL("Podajnik znowu podaje")));
    }
    // piec zgasł: od pół godziny podaje bez przerwy, a woda jest chłodna i dalej stygnie
    bool pali = czas_ok && d->ost_tryb == T_PALI && d->tryb_od && (uint32_t) teraz > d->tryb_od + 1800;
    bool zimno = !std::isnan(woda) && !std::isnan(woda_trend) && woda < ust.zgasl_temp;
    if (!zgasl && pali && zimno && woda_trend < -2.0f) {
      if (++zgasl_s_ >= 300) {
        zgasl = true;
        loguj_(K_ALARM, esphome::str_sprintf("Piec chyba zgasl: podajnik pracuje, a woda ma %.1f i stygnie", woda));
      }
    } else {
      zgasl_s_ = 0;
    }
    if (zgasl && (std::isnan(woda) || woda > ust.zgasl_temp + 3 || woda_trend > 2.0f)) {
      zgasl = false;
      loguj_(K_OK, TL("Woda znowu sie grzeje"));
    }
    bool pop = popiol_kg() >= ust.popiel_poj;
    if (pop && !s->alarm_pop) {
      s->alarm_pop = 1;
      loguj_(K_ALARM, TL("Popielnik pelny (szacunek ") + koc_kg(popiol_kg()) + TL(") - czas oproznic"));
      brudne_ = true;
    }
  }
};

inline Kociol koc;

// =====================================================================
//  Pompa CO - licznik pracy (wejście wybierane w ustawieniach, np. moduł
//  optoizolacji 230 V równolegle do zasilania pompy). Czas pracy i liczba załączeń: dziś,
//  wczoraj i od początku. Zapis w NVS (osobny klucz - stan kotła bez zmian)
//  co 5 min, gdy coś się zmieniło, i przed restartem.
// =====================================================================
struct PompaStan {
  uint32_t magic;
  int32_t dzien;            // dni od 1970 dla liczników "dziś"
  uint32_t sek_dzis, zal_dzis;
  uint32_t sek_wczoraj, zal_wczoraj;
  uint32_t sek_razem, zal_razem;
};
static const uint32_t POMPA_MAGIC = 0x504F4D31;  // "POM1"

class Pompa {
 public:
  PompaStan s{};
  bool aktywny = false;
  std::function<void(Kat, const std::string &)> log;

  void init() {
    nvs_handle_t h;
    bool ok = false;
    if (pogoda::pamiec.otworz("kolaj_pomp", NVS_READONLY, &h) == ESP_OK) {
      size_t rozm = sizeof(s);
      ok = nvs_get_blob(h, "stan", &s, &rozm) == ESP_OK && rozm == sizeof(s) && s.magic == POMPA_MAGIC;
      nvs_close(h);
    }
    if (!ok) {
      memset(&s, 0, sizeof(s));
      s.magic = POMPA_MAGIC;
    }
  }

  void zapisz(bool wymus = false) {
    if ((!brudne_ && !wymus) || koc.tylko_podglad) return;
    nvs_handle_t h;
    if (pogoda::pamiec.otworz("kolaj_pomp", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_blob(h, "stan", &s, sizeof(s));
    nvs_commit(h);
    nvs_close(h);
    brudne_ = false;
  }

  void zdarzenie(bool praca, bool licz) {
    if (praca && !aktywny && licz) {
      s.zal_dzis++;
      s.zal_razem++;
      brudne_ = true;
    }
    aktywny = praca;
    zmiana = true;
  }

  // co sekundę
  void tick(time_t t, bool t_ok) {
    if (t_ok && koc.dzis() > 0) {
      int32_t d = koc.dzis();  // ta sama doba co kocioł
      if (d != s.dzien) {
        if (s.dzien != 0) {
          if (log && (s.sek_dzis || s.zal_dzis))
            log(K_CYKL, esphome::str_sprintf("Pompa CO wczoraj: %s, %u zalaczen", koc_czas_pracy(s.sek_dzis).c_str(),
                                             (unsigned) s.zal_dzis));
          bool kolejny = d == s.dzien + 1;
          s.sek_wczoraj = kolejny ? s.sek_dzis : 0;
          s.zal_wczoraj = kolejny ? s.zal_dzis : 0;
        }
        s.dzien = d;
        s.sek_dzis = 0;
        s.zal_dzis = 0;
        brudne_ = true;
        zmiana = true;
      }
    }
    if (aktywny) {
      s.sek_dzis++;
      s.sek_razem++;
      brudne_ = true;
    }
    if (++licz_zapis_ >= 300) {
      licz_zapis_ = 0;
      zapisz();
    }
  }

  void zeruj_razem() {
    if (koc.tylko_podglad) return;
    s.sek_razem = 0;
    s.zal_razem = 0;
    brudne_ = true;
    zapisz(true);
  }

  // "pracuje / stoi" + krótki opis do kafelka
  std::string opis() const {
    return std::string(aktywny ? TL("PRACUJE") : TL("stoi")) + TL("   dzis ") + koc_czas_pracy(s.sek_dzis) +
           esphome::str_sprintf(", %u zal.", (unsigned) s.zal_dzis);
  }

  bool zmiana = false;

 private:
  bool brudne_ = false;
  int licz_zapis_ = 0;
};
inline Pompa pompa;

// Rola czujnika DS18B20: lista wyboru "DS1".."DS4" / "brak" -> indeks 0..3 albo -1
template<typename S> inline int ds_nr(S *sel) {
  for (int i = 0; i < 4; i++)
    if (sel->current_option() == std::string("DS") + char('1' + i)) return i;
  return -1;
}

}  // namespace kolaj
