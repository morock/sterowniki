// =====================================================================
//  Kocioł 2,8" - ekrany kotła (320x240 poziomo)
//
//  Płytka nie ma PSRAM, dlatego w pamięci jest tylko to, co widać: strona
//  główna kotła znika po przejściu na inny ekran, a treść ekranów Zasyp,
//  Spalanie, Liczniki i Ustawienia kotła (wspólna strona) - po wyjściu z nich.
//
//  Kolory podaje się w wersji ciemnej z motywy.h - barwa() zamienia je
//  na wybrany motyw. Napisy bez polskich znaków (wbudowana czcionka).
// =====================================================================
#pragma once
#include <functional>
#include <memory>
#include <new>
#include <string>
#include "jezyk.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/switch/switch.h"
#include "kociol.h"
#include "esp_heap_caps.h"
#include "lvgl.h"
#include "duze_cyfry.h"
#include "motywy.h"
#include "klawisze.h"
#include "synchro.h"
#include "przypomnienia.h"
#include "dzwieki.h"
#include "czujniki.h"
#include "duzy.h"

namespace kolaj {

using pogoda::barwa;

// numery ekranów (zmienna "ekran" w YAML; 0..4 należą do Pogodynki)
enum EkranKotla { E_ZASYP = 6, E_SPALANIE = 7, E_PORCJA = 8, E_USTAWIENIA = 9, E_AKW = 10, E_MODULY = 11, E_HARM = 12, E_MENU = 13,
                 E_FUNKCJA = 14, E_WPIS = 15, E_WIFI = 16, E_CZUJNIKI = 17, E_BUDZIKI = 18, E_BUDZIK = 19, E_MAG = 23,
                 E_POGODA = 26, E_MIASTA = 27, E_PODLACZ = 28, E_WPS = 29, E_BATERIA = 30, E_BATUST = 31, E_KOPIA = 32, E_URZ = 33,
                 E_BATCYKLE = 34, E_BATWYKRES = 35, E_GRY = 36, E_WEBASTO = 37, E_REK_HTTP = 38, E_DOM = 39, E_PIN = 40, E_PANEL = 41, E_SERWIS = 42, E_ZDALNY = 45, E_POBOR = 47, E_MONITOR = 48, E_MONPLIKI = 49, E_CONOWEGO = 50, E_POPIOL = 51, E_DODAJ = 52, E_GPS = 53, E_CISWYK = 55 /* 54 = ekran Kot */, E_REK_OT = 56, E_KAFLE = 57, E_KAFNAZWA = 58, E_PRACA = 59, E_PRACA1 = 60,
                 E_LICZNIK = 61, E_LICPROFIL = 62, E_LICUST = 63, E_LICKAL = 64, E_LICSYG = 65, E_LICTANK = 66, E_LICWYK = 67, E_LICZNIKI = 68, E_LICTEST = 69, E_RUCH = 70, E_CAN = 71, E_URZ1 = 72, E_WEJ = 73, E_WEJNOGI = 74, E_WEJ1 = 75, E_WYJ = 76, E_WYJ1 = 77, E_OBS = 78, E_OBS1 = 79, E_DHT8 = 80, E_DHT81 = 81, E_EKRANY = 82, E_KOMPDOD = 83, E_SIECWYK = 44 };
// co pokazuje strona główna
enum Widok { V_BRAK, V_KOCIOL, V_AKWARIUM, V_REKUPERACJA, V_ZEGAR, V_CZUJNIKI, V_ZDALNE, V_RADIO, V_LICZNIK, V_SAMOCHOD };

// akcje przycisków - obsługa w YAML (kui.akcja)
enum Akcja {
  A_ZASYP, A_SPALANIE, A_PORCJA, A_POPIOL, A_USTAWIENIA, A_POGODA, A_DZIENNIK, A_OBROC, A_DHT, A_WODA, A_POWROT,
  A_DODAJ, A_USTAW_STAN, A_POPIOL_ZWAZONY, A_POPIOL_PUSTY, A_KAL_START, A_KAL_ZAPISZ, A_ZERUJ_STAT, A_ZERUJ_POMPE, A_ZASOB_PUSTY, A_DODAJ_PUSTY, A_DODAJ_MINUS, A_DODAJ_PYTAJ, A_SZUKAJ, A_ZABLOKOWANE,
  A_MODULY, A_AKW_WYKRES, A_INFO, A_HARM, A_MENU, A_NIC, A_WIFI, A_BUDZIKI, A_FUNKCJA, A_CZUJNIKI, A_MAG,
  A_UST_FUNKCJI, A_NAZWA, A_SZUKAJ_CZ, A_ODSWIEZ, A_WPIS_DRUGI, A_WPIS_OK, A_SIEC_NAZWA, A_BUD_MEL, A_BUD_GLOS, A_PRAWA,
  A_PROGNOZA, A_MIASTO, A_PODLACZ, A_DRZEMKA, A_WPS, A_WPS_STOP,
  A_BATERIA, A_BATDET, A_BATWYKRES, A_BAT_ZERUJ, A_BAT_KIER, A_BAT_MNIEJ, A_BAT_WIECEJ, A_BATUST, A_BAT_VM, A_BAT_VP, A_BAT_VZERO, A_BATCYKLE, A_BAT_TEST, A_BAT_NOWA, A_BAT_WPISZ, A_SIECWYK, A_WSTECZ,
  A_KOPIA, A_KOPIA_ZAPISZ, A_URZ, A_URZ_SZUKAJ, A_URZ_ZAPISZ, A_URZ_ZAPOMNIJ, A_URZ_DODAJ0, A_URZ_USUN0 = A_URZ_DODAJ0 + 12, A_URZ_USUN_OST = A_URZ_USUN0 + 11,
  A_TEST, A_TEST_STOP, A_RAPORT, A_SD, A_HASLO, A_HISTORIA, A_RESTART, A_AWARYJNY, A_PAKIET, A_NOWOSCI, A_NOWOSCI_SIEC, A_POKAZ, A_POKAZ_KOLO,
  A_GRY, A_GRA_BOMBA, A_GRA_POTWORKI, A_GRA_SAPER, A_GRA_MEMORY, A_GRA_WYBOR, A_GRA_RANKING, A_GRA_ZALOGUJ, A_GRA_WYLOGUJ,
  A_WEBASTO, A_WWW,
  A_WEBASTO_WL, A_WEBASTO_TIMER_M, A_WEBASTO_TIMER_P,
  A_WEBASTO_TEMP_M, A_WEBASTO_TEMP_P, A_WEBASTO_ALARM_M, A_WEBASTO_ALARM_P,
  A_PRZYP0, A_PRZYP_OST = A_PRZYP0 + 2,  // przypomnienia.h: zrobione dzisiaj
  A_ZDALNY, A_ZDALNY_ZAPOMNIJ,  // zdalny.h
  A_POBOR, A_POBOR_START,  // pobor.h
  A_MONITOR, A_MONITOR_STOP, A_MONITOR_WYJDZ, A_MONITOR_NOWSZE, A_MONITOR_STARSZE, A_MONPLIKI, A_MONPLIK0, A_MONPLIK_OST = A_MONPLIK0 + 4, A_MONSIEC0, A_MONSIEC_OST = A_MONSIEC0 + 15,  // monitor_sieci.h
  A_PILOT0, A_PILOT_OST = A_PILOT0 + 13, A_PILOT_WEZ0, A_PILOT_WEZ_OST = A_PILOT_WEZ0 + 11,  // pilot.h; WEZ0 + radio na ekran główny
  A_GPS, A_GPS_K0, A_GPS_PIN0 = A_GPS_K0 + 5, A_GPS_WYL = A_GPS_PIN0 + 4, A_GPS_AUTO, A_GPS_TRASA, A_GPS_TU, A_GPS_USUN, A_GPS_WYSYLKA, A_GPS_KOD, A_GPS_ZERUJ,  // gps_ekran.h
  A_CISWYK, A_CIS_ZAMIEN,  // czujnik_bme.h
  A_RUCH, A_RUCH_KAL, A_RUCH_N, A_RUCH_ODWR, A_RUCH_POZIOM, A_RUCH_OBROC, A_RUCH_DRUGI,  // ruch_ekran.h
  A_CAN, A_CAN_WL, A_CAN_ZAPIS, A_CAN_ZNAK, A_CAN_STRONA, A_CAN_ZMIANY, A_CAN_SAM,  // can_ekran.h
  A_URZ_INFO0, A_URZ_INFO_OST = A_URZ_INFO0 + 23, A_LCD_DUZE, A_LCD_MALE, A_LCD_WYL, A_LCD_SWIATLO, A_LCD_STRONA, A_LCD_POZNAJ,  // urz_ekran.h
  A_WEJ, A_WEJ_NOGI, A_WEJ_RUCH35, A_WEJ_NAZWA, A_WEJ_ODWR, A_WEJ_KOM, A_WEJ_EKR, A_WEJ_USUN, A_WEJ_ROD0, A_WEJ_I0 = A_WEJ_ROD0 + 6, A_WEJ_N0 = A_WEJ_I0 + 8, A_WEJ_OST = A_WEJ_N0 + 15,  // we_ekran.h
  A_EKS_ZGODA, A_EKS_COFNIJ,  // urz_ekran.h
  A_WYJ, A_WYJ_NOGI, A_WYJ_NISKI, A_WYJ_WYSOKI, A_WYJ_CZAS, A_WYJ_NAZWA, A_WYJ_USUN, A_WYJ_I0, A_WYJ_K0 = A_WYJ_I0 + 8, A_WYJ_OST = A_WYJ_K0 + 7,  // wy_ekran.h
  A_AKT_AUTO,  // nowosci.h
  A_DHT8, A_DHT8_EKS, A_DHT8_SZUKAJ, A_DHT8_NAZWA, A_DHT8_USUN, A_DHT8_I0, A_DHT8_OST = A_DHT8_I0 + 7,  // dht8_ekran.h
  A_OBS, A_OBS0, A_OBS_OST = A_OBS0 + 29,  // obslugiwane.h
  A_CONOWEGO, A_ZM_NOWSZE, A_ZM_STARSZE, A_ZM0, A_ZM_OST = A_ZM0 + 11,  // co_nowego.h
  A_EKRAN_WYLACZ, A_DOTYK_BLOK, A_DZIAL0, A_DZIAL_OST = A_DZIAL0 + 6,  // DZIAL0 + dział ustawień
  A_UST_REK, A_REK_HIST_CZYSC, A_REK_OT, A_REK_DOM, A_REK_HTTP, A_REK_HTTP0,
  // niżej każda pozycja to początek grupy numerów
  A_ZDALNY0 = A_REK_HTTP0 + 5,  // + przycisk na ekranie "Dom z daleka"
  A_DOM = A_ZDALNY0 + 6, A_DOM_SERWIS, A_DOM_PIN, A_DOM_WYLOGUJ, A_DOM_BLOKADA, A_DOM_DZIECI, A_DOM_WSPOLNE,  // domownicy.h
  A_DOM_OSOBA0, A_CYFRA0 = A_DOM_OSOBA0 + 6, A_PANEL0 = A_CYFRA0 + 11, A_PANEL_N0 = A_PANEL0 + 9,
  A_DOM_IMIE0 = A_PANEL_N0 + 9, A_DOM_KASUJ0 = A_DOM_IMIE0 + 6,
  A_GLOWNY0 = A_DOM_KASUJ0 + 6, // + co pokazuje ekran główny (Glowny w uklad.h)
  A_ROLA0 = A_GLOWNY0 + 3,         // + funkcja modułu
  A_SZCZ0 = A_ROLA0 + 6,           // + własny czujnik: wykres i szczegóły
  A_NAZWA_CZ0 = A_SZCZ0 + 6, A_GLOWNY_CZ0 = A_NAZWA_CZ0 + 6,
  A_BUDZIK0 = A_GLOWNY_CZ0 + 6, A_BUDZIK_WL0 = A_BUDZIK0 + 5,
  A_SIEC0 = A_BUDZIK_WL0 + 5, A_SIEC_USUN0 = A_SIEC0 + 8,
  A_GRUPA0 = A_SIEC_USUN0 + 8,     // + numer nagłówka grupy ustawień
  A_MIASTO0 = A_GRUPA0 + 128,       // + wynik wyszukiwania
  A_KOP_WSP0 = A_MIASTO0 + 5, A_KOP_WSZ0 = A_KOP_WSP0 + 8,  // + kopia ustawień na karcie
  A_AKW0 = A_KOP_WSZ0 + 8, A_MODUL0 = A_AKW0 + 8,  // A_AKW0 + czujnik, A_MODUL0 + miejsce na liście (0 = ten moduł)
  A_KLUCZ = A_MODUL0 + 100,  // klucz_www.h
  A_NOWOSCI_POZNIEJ,  // nowosci.h
  A_KOMP_PELNY,  // kompozycje.h: pełny widok pieca albo rekuperatora
  // kafelki_ekran.h: + numer kafelka (kafelki.h) albo czujnika
  A_KAFLE, A_KAF_AUTO, A_KAF_G0, A_KAF_D0 = A_KAF_G0 + 14, A_KAF_W0 = A_KAF_D0 + 14, A_KAF_N0 = A_KAF_W0 + 14,
  A_KAFN_WPISZ = A_KAF_N0 + 14, A_KAFN_DOM, A_KAFN_GOT0, A_PRACA = A_KAFN_GOT0 + 6, A_PRACA_ZERUJ, A_PRACA0, A_PRACA_OST = A_PRACA0 + 6,
  // licznik_ekran.h: + numer licznika, profil, ustawienie, klawisz -10..+10
  A_LICZNIKI, A_LIC_OTW0, A_LIC_PROF0 = A_LIC_OTW0 + 2, A_LIC_U0 = A_LIC_PROF0 + 13, A_LIC_D0 = A_LIC_U0 + 20,
  A_LIC_PROFILE = A_LIC_D0 + 4, A_LIC_UST, A_LIC_WYK, A_LIC_SYG, A_LIC_SYG_ZERUJ, A_LIC_ZERUJ, A_LIC_PLUS, A_LIC_MINUS, A_LIC_COFNIJ, A_LIC_KAL,
  A_LIC_KAL_START, A_LIC_WAGA, A_LIC_GPS, A_LIC_KAL_ZAPISZ, A_LIC_WPISZ, A_LIC_TANK, A_LIC_PELNA, A_LIC_CZESC, A_LIC_POPRAW, A_LIC_ZOSTAW,
  A_LIC_TEST, A_LIC_T_CZAS0, A_LIC_T_STOP = A_LIC_T_CZAS0 + 7, A_LIC_T_NOWY, A_LIC_T_NAZWA, A_LIC_DRUGI, A_LIC_OST,
  // kompozycje_edycja.h: + numer kompozycji; A_KOMP_DOD0 + rodzaj kafelka albo (od KK_ILE) miejsce modułu na liście
  A_EKRANY, A_EKR_GOTOWE, A_KOMP_DODAJ, A_KOMP_NAZWA, A_EKR_ED0, A_EKR_WL0 = A_EKR_ED0 + 8, A_EKR_AUTO0 = A_EKR_WL0 + 8,
  A_KOMP_DOD0 = A_EKR_AUTO0 + 8, A_KOMP_OST = A_KOMP_DOD0 + 127
};

// zwykłe ustawienie trzymane w strukturze programu (bez encji Home Assistanta - oszczędność RAM)
struct UstProste {
  float (*get)();
  void (*set)(float);
  float min, max, krok;
  const char *const *opcje;  // nazwy wartości 0, 1, 2... albo nullptr = liczba
};
static const char *const NIE_TAK[2] = {"NIE", "TAK"};

// pozycja na liście ustawień: liczba, lista wyboru albo przełącznik (same puste = nagłówek)
struct Pozycja {
  const char *nazwa;
  esphome::number::Number *liczba;
  esphome::select::Select *wybor;
  esphome::switch_::Switch *wl;
  const char *format;  // dla liczby, np. "%.0f kg"
  const UstProste *u;
  // wiersz z przyciskiem (akcja) albo z samym tekstem; format "!" = przycisk działa po przytrzymaniu, "?" = opis na całą szerokość
  const char *przycisk;
  int akcja;
  std::string (*tekst)();
  bool opis() const { return format && *format == '?'; }
  bool przytrzymaj() const { return format && *format == '!'; }  // ważna zmiana: tylko długie naciśnięcie
  bool naglowek() const { return !liczba && !wybor && !wl && !u && !przycisk && !tekst && !opis(); }
};

struct Odczyty {
  float woda = NAN, powrot = NAN, spaliny = NAN, piwnica = NAN, dht = NAN, wilg = NAN;
};
// kafelek ekranu głównego: nazwa, dopisek, wartość
struct KafUI {
  lv_obj_t *n, *o, *w;
  const lv_font_t *fw;
  bool waski;
};

struct KafDht {  // duży kafel czujnika: nazwa, temperatura, wilgotność, max i min z 24 h
  lv_obj_t *n, *t, *h, *kreska, *mm[4];
  bool szeroki;
};
// ikony stanu: poziom z siły sygnału i z procentów
inline int poziom_wifi(bool jest, int rssi) { return !jest ? -1 : rssi >= -60 ? 3 : rssi >= -70 ? 2 : rssi >= -80 ? 1 : 0; }
inline int poziom_baterii(int proc) { return proc >= 88 ? 4 : proc >= 63 ? 3 : proc >= 38 ? 2 : proc >= 13 ? 1 : 0; }

struct KocUI {
  Odczyty o;                // odczyty pieca (własne albo z sieci)
  float wt[pogoda::CZUJNIKI] = {NAN, NAN, NAN, NAN, NAN, NAN}, wh[pogoda::CZUJNIKI] = {NAN, NAN, NAN, NAN, NAN, NAN};  // własne czujniki
  std::string ssid;         // sieć, z którą moduł jest połączony
  std::function<void()> po_budowie;  // zegar i ikony po przebudowie ekranu głównego
  std::function<void(int)> akcja;
  esphome::number::Number *wpis = nullptr, *pop_wpis = nullptr;
  esphome::number::Number *porcja[2] = {};  // g/s i g na załączenie (piec.yaml); w module bez sterownika pieca puste
  bool porcja_zapisz = false;               // pytanie przy zasypie: czy zapisać porcję wyliczoną z poprzedniego
  static const int POZYCJI = 144;  // v0.39: kocioł ma ich ponad 100, przy 88 ostatnie grupy znikały z listy
  Pozycja *poz = nullptr;          // patrz spis()
  int ile_poz = 0;
  int dzial = -1;  // ustawienia: otwarty dział (v0.62), -1 = lista działów
  int grupa = -1;  // ustawienia: -1 = lista grup, inaczej numer nagłówka grupy
  bool funkcja_z_ust = false;  // ustawienia funkcji otwarte z listy działów (tam wraca)
  bool tylko_funkcja = false;  // ustawienia: tylko grupy własnej funkcji
  int skad = 0;          // ekran, z którego otwarto grupę ustawień
  int io_glosnik = 26;   // pin głośnika (w Samochodzie 22)
  esphome::number::Number *glosnosc = nullptr;  // po zmianie tej liczby gra próbka
  int probka = 0;        // głośność próbki, która zaraz zagra
  uint32_t probka_ms = 0;
  void zagraj_probke(int glos) {  // ćwierć sekundy po ostatniej zmianie (przytrzymany przycisk = jedna próbka)
    probka = glos;
    probka_ms = esphome::millis() | 1;
  }
  int budzik = 0;        // edytowany budzik
  uint32_t podpis = 0;   // skład listy modułów w chwili budowy
  lv_obj_t *lista = nullptr;
  const char *nazwa_dht = "DHT";
  // v0.76: spis ustawień (4-5 kB) powstaje przy pierwszym użyciu, a po zamknięciu ustawień znika;
  // kto czyta poz, najpierw woła spis(). Numery pozycji są za każdym razem te same.
  void (*buduj_spis)() = nullptr;
  int spis() {
    if (!poz && buduj_spis && (poz = (Pozycja *) malloc(POZYCJI * sizeof(Pozycja)))) {
      ile_poz = 0;
      buduj_spis();
      if (auto *n = (Pozycja *) realloc((void *) poz, (ile_poz + 1) * sizeof(Pozycja))) poz = n;
    }
    return ile_poz;
  }
  void zwolnij_spis() {
    free((void *) poz);
    poz = nullptr;
    ile_poz = 0;
  }
  void dodaj_poz(const Pozycja &p) {
    if (ile_poz >= POZYCJI) {
      ESP_LOGE("kociol", "Za duzo ustawien: %s", p.nazwa);
      return;
    }
    poz[ile_poz++] = p;
  }

  // strona główna (puste, gdy nie jest wyświetlana)
  lv_obj_t *strona = nullptr;
  int co = V_KOCIOL;   // wybrany widok
  int jest = V_BRAK;   // widok, który teraz istnieje na stronie
  int komp = 0, komp_jest = 0;  // kompozycja przesuwana palcem (kompozycje.h), 0 = ekran główny
  lv_obj_t *at[4] = {}, *an[4] = {};  // rekuperacja: temperatury
  int akw_cz = 0;      // czujnik na wykresie
  lv_obj_t *rb[10] = {};  // rekuperacja: przyciski (2 rzędy po 5)
  lv_obj_t *rk_n[6] = {}, *rk_w[6] = {}, *rk_o[6] = {};  // rekuperacja: 6 kafli (nazwa, wartość, opis)
  std::string komunikat;   // wynik polecenia na pasku stanu
  uint32_t komunikat_do = 0;
  const char *wersja = "";
  lv_obj_t *czas = nullptr, *data = nullptr, *osoba = nullptr, *ik_sd = nullptr, *ik_ha = nullptr, *ik_wifi = nullptr;
  lv_obj_t *ik_bat = nullptr, *ik_proc = nullptr;
  int zasieg = -1;          // zapalone łuki antenki: -1 brak sieci, 0 sama kropka ... 3 wszystkie
  // v0.95: zegar z dużymi kaflami czujników (zegar_ekran.h)
  KafDht dht[4] = {};
  lv_obj_t *data_dz = nullptr, *pog[3] = {}, *bud[2] = {};
  int ncz = 0;
  // wspólny układ: nazwa na pasku, duża liczba, kafelki, dół
  lv_obj_t *nazwa = nullptr, *podnazwa = nullptr, *duze = nullptr, *jedn = nullptr, *stan = nullptr;
  KafUI kl[2] = {}, kp[5] = {};
  int nl = 0, np = 0, dol = 0;
  int akc[14] = {};  // co otwiera: 0 duża liczba, 1-2 lewe, 3-7 prawe, 8 dół; kompozycje: 1 + kafelek
  lv_obj_t *tekst = nullptr, *doby = nullptr, *bat = nullptr, *bat_bar = nullptr;
  uint32_t doby_suma = 0;
  lv_obj_t *mini = nullptr, *mini_l = nullptr, *mini_p = nullptr;  // mały wykres z 24 h
  uint32_t mini_ms = 0;

  // strona podrzędna (wskaźniki ważne tylko, gdy jest otwarta)
  int otwarty = 0;
  lv_obj_t *a[8] = {};
  lv_obj_t *bar = nullptr, *wykres = nullptr;
  int bat_okres = 0;
  bool bat_volty = false;  // wykres baterii: napięcie zamiast procentu
  lv_obj_t *okres[5] = {};
  lv_obj_t *tab[3][5] = {};
  lv_obj_t *zal[KOC_ZAL] = {};
  lv_obj_t *wart[POZYCJI] = {};
  lv_obj_t *klaw = nullptr;
  lv_obj_t *odsw = nullptr;  // przycisk odświeżania w nagłówku (istnieje zawsze)
};
inline KocUI kui;

// ---------------------------------------------------------------------
//  Style wspólne (mniej pamięci niż kolory ustawiane w każdym elemencie)
// ---------------------------------------------------------------------
inline lv_style_t st_karta, st_wiersz, st_btn, st_pusty;

inline void style_kolory() {
  pogoda::motyw_styl(&st_karta, 0x1E2630);
  pogoda::motyw_styl(&st_wiersz, 0x2C3846);
  pogoda::motyw_styl(&st_btn, 0x37474F);
  pogoda::klawisz_styl(&st_btn, 2);
}
inline void style_init() {
  for (auto *s : {&st_karta, &st_wiersz, &st_btn, &st_pusty}) {
    lv_style_init(s);
    lv_style_set_border_width(s, 0);
    lv_style_set_radius(s, 8);
  }
  lv_style_set_pad_all(&st_karta, 5);
  lv_style_set_pad_row(&st_karta, 4);
  lv_style_set_pad_all(&st_wiersz, 0);
  lv_style_set_pad_left(&st_wiersz, 8);
  lv_style_set_pad_right(&st_wiersz, 3);
  lv_style_set_pad_column(&st_wiersz, 4);
  lv_style_set_pad_all(&st_btn, 2);
  lv_style_set_radius(&st_btn, 6);
  lv_style_set_pad_all(&st_pusty, 0);
  lv_style_set_pad_column(&st_pusty, 4);
  lv_style_set_bg_opa(&st_pusty, LV_OPA_TRANSP);
  style_kolory();
}

inline void style_przygotuj() {
  static bool gotowe = false;
  if (!gotowe) style_init();
  gotowe = true;
}

// ---------------------------------------------------------------------
//  Klocki
// ---------------------------------------------------------------------
inline lv_obj_t *u_napis(lv_obj_t *r, const char *t, const lv_font_t *f, uint32_t kolor) {
  lv_obj_t *l = lv_label_create(r);
  lv_label_set_text(l, t);
  lv_obj_set_style_text_font(l, f, 0);
  lv_obj_set_style_text_color(l, barwa(kolor), 0);
  return l;
}
inline lv_obj_t *u_napis_xy(lv_obj_t *r, int x, int y, const char *t, const lv_font_t *f, uint32_t kolor) {
  lv_obj_t *l = u_napis(r, t, f, kolor);
  lv_obj_set_pos(l, x, y);
  return l;
}
inline lv_obj_t *u_opis(lv_obj_t *r, const char *t, uint32_t kolor = 0x8A949E) {  // zawijany, na całą szerokość
  lv_obj_t *l = u_napis(r, t, &lv_font_montserrat_12, kolor);
  lv_obj_set_width(l, lv_pct(100));
  lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
  return l;
}
inline lv_obj_t *u_pole(lv_obj_t *r, lv_style_t *st) {
  lv_obj_t *o = lv_obj_create(r);
  lv_obj_add_style(o, st, 0);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
  if (st == &st_karta || st == &st_wiersz) pogoda::karta_tekst(o);
  return o;
}
inline void akcja_cb(lv_event_t *e) {
  if (kui.akcja) kui.akcja((int) (intptr_t) lv_event_get_user_data(e));
}
// akcja zależna od tego, co kafelek właśnie pokazuje
inline void akcja_nr_cb(lv_event_t *e) {
  const int a = kui.akc[(int) (intptr_t) lv_event_get_user_data(e)];
  if (kui.akcja && a != A_NIC) kui.akcja(a);
}
inline lv_obj_t *u_kafel(lv_obj_t *r, int x, int y, int w, int h, int akcja) {
  lv_obj_t *o = u_pole(r, &st_karta);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, barwa(0x2C3846), LV_STATE_PRESSED);
  lv_obj_add_event_cb(o, akcja_cb, LV_EVENT_CLICKED, (void *) (intptr_t) akcja);
  pogoda::klawisz(o);
  return o;
}
inline lv_obj_t *u_przycisk(lv_obj_t *r, const char *t, lv_event_cb_t cb, lv_event_code_t kiedy, int dane,
                            uint32_t kolor = 0, const lv_font_t *f = &lv_font_montserrat_14) {
  lv_obj_t *b = lv_button_create(r);
  lv_obj_add_style(b, &st_btn, 0);
  lv_obj_set_height(b, 32);
  if (kolor) lv_obj_set_style_bg_color(b, barwa(kolor), 0);
  lv_obj_t *l = lv_label_create(b);
  lv_label_set_text(l, t);
  if (f != &lv_font_montserrat_14) lv_obj_set_style_text_font(l, f, 0);  // 14 = czcionka domyślna
  lv_obj_center(l);
  lv_obj_add_event_cb(b, cb, kiedy, (void *) (intptr_t) dane);
  return b;
}
// przycisk na całą szerokość karty
inline lv_obj_t *u_przycisk_szer(lv_obj_t *r, const char *t, lv_event_code_t kiedy, int akcja, uint32_t kolor = 0,
                                 const lv_font_t *f = &lv_font_montserrat_14) {
  lv_obj_t *b = u_przycisk(r, t, akcja_cb, kiedy, akcja, kolor, f);
  lv_obj_set_width(b, lv_pct(100));
  return b;
}
inline lv_obj_t *u_rzad(lv_obj_t *r, int h, lv_style_t *st = &st_pusty) {
  lv_obj_t *o = u_pole(r, st);
  lv_obj_set_size(o, lv_pct(100), h);
  lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
  return o;
}
inline lv_obj_t *u_karta(lv_obj_t *r, const char *tytul, uint32_t kolor) {
  lv_obj_t *k = u_pole(r, &st_karta);
  lv_obj_set_size(k, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
  u_napis(k, tytul, &lv_font_montserrat_14, kolor);
  return k;
}
inline lv_obj_t *u_pasek(lv_obj_t *r, int h) {
  lv_obj_t *b = lv_bar_create(r);
  lv_obj_set_size(b, lv_pct(100), h);
  lv_bar_set_range(b, 0, 100);
  return b;
}
inline void u_txt(lv_obj_t *o, const std::string &t) {  // bez zmiany tekstu nie ma przerysowania
  if (o && strcmp(lv_label_get_text(o), TL(t.c_str())) != 0) lv_label_set_text(o, t.c_str());
}
inline void u_kolor(lv_obj_t *o, uint32_t c) {
  if (!o) return;
  lv_color_t n = barwa(c), b = lv_obj_get_style_text_color(o, LV_PART_MAIN);
  if (!lv_color_eq(n, b)) lv_obj_set_style_text_color(o, n, 0);
}
inline void u_bar(lv_obj_t *bar, float proc, uint32_t kolor) {
  if (!bar) return;
  lv_bar_set_value(bar, std::isnan(proc) ? 0 : (int) std::min(100.0f, std::max(0.0f, proc)), LV_ANIM_OFF);
  if (!lv_color_eq(lv_obj_get_style_bg_color(bar, LV_PART_INDICATOR), barwa(kolor))) {
    lv_obj_set_style_bg_color(bar, barwa(0x56606B), LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, barwa(kolor), LV_PART_INDICATOR);
  }
}

// ---------------------------------------------------------------------
//  Strona główna kotła
// ---------------------------------------------------------------------

inline void mini_wyczysc();
inline void usun_glowna() {
  if (!kui.jest) return;
  mini_wyczysc();
  kui.jest = V_BRAK;
  for (int i = 0; i < 4; i++) kui.at[i] = kui.an[i] = nullptr;
  for (int i = 0; i < 6; i++) kui.rk_n[i] = kui.rk_w[i] = kui.rk_o[i] = nullptr;
  for (auto &o : kui.rb) o = nullptr;
  for (auto &k : kui.kl) k = {};
  for (auto &k : kui.kp) k = {};
  for (auto &k : kui.dht) k = {};
  for (auto &o : kui.pog) o = nullptr;
  kui.bud[0] = kui.bud[1] = nullptr;
  kui.ncz = 0;
  for (lv_obj_t **o : {&kui.nazwa, &kui.podnazwa, &kui.czas, &kui.data, &kui.osoba, &kui.ik_sd, &kui.ik_ha, &kui.ik_wifi, &kui.ik_bat, &kui.ik_proc, &kui.data_dz, &kui.duze, &kui.jedn, &kui.stan,
                       &kui.tekst, &kui.doby, &kui.bat, &kui.bat_bar, &kui.mini, &kui.mini_l, &kui.mini_p})
    *o = nullptr;
  // element 0 to pole tytułu z YAML (klik = Informacje) - zostaje
  while (lv_obj_get_child_count(kui.strona) > 1) lv_obj_delete(lv_obj_get_child(kui.strona, -1));
}

// Przejście na ekran Pogodynki (informacje, dziennik, szczegóły): najpierw znika strona
// główna kotła, potem powstaje nowa treść - oba naraz nie mieszczą się w RAM.
// Dopiero po zakończeniu obsługi kliknięcia, bo kliknięty element też jest usuwany.
inline std::function<void()> dokad;
inline void przejdz(std::function<void()> f) {
  dokad = std::move(f);
  lv_async_call([](void *) {
    usun_glowna();
    if (dokad) dokad();
    dokad = nullptr;
  }, nullptr);
}

// jedyny przycisk ekranu głównego: duża zębatka w prawym dolnym rogu (Menu)
inline void u_zebatka(lv_obj_t *s) {
  lv_obj_t *b = u_przycisk(s, LV_SYMBOL_SETTINGS, akcja_cb, LV_EVENT_CLICKED, A_MENU, 0x1E88E5, &pogoda::cyfry_28);
  lv_obj_set_pos(b, 262, 182);
  lv_obj_set_size(b, 54, 54);
}
inline void mini_rysuj(lv_event_t *e);


// ---------------------------------------------------------------------
//  Rekuperacja: 4 temperatury, biegi, wietrzenie, harmonogram
// ---------------------------------------------------------------------
// polecenie z ekranu: do własnego modułu wprost, do innego przez sieć
inline void rek_polec(int co, float v, uint32_t ts = 0) {
  if (sync_modul.rola == M_REKUPERACJA) rek.wykonaj(co, v, ts, TL("ekran"));
  else sync_modul.polec(co, v, ts);
  koc.zmiana = true;
}
inline void rek_cb(lv_event_t *e) {  // 0..4 tryb, 5 / 6 wietrzenie 2 / 3, 7 boost
  int n = (int) (intptr_t) lv_event_get_user_data(e);
  if (n == 7) return rek_polec(P_REK_BOOST_WL, !rek.d.u.boost_wl);
  #ifdef Z_REK_OT
  if (rek.piec_biegow()) {  // górny rząd: biegi 1-5, dolny: OFF i wietrzenie
    if (n < 5) return rek_polec(P_REK_TRYB, n < 3 ? n + 1 : n + 2);
    if (n == 6) return rek_polec(P_REK_WIETRZ, 3);
    n = TRYB_OFF;
  }
  #endif
  if (n == TRYB_OFF && rek.d.u.tryb == TRYB_OFF) rek_polec(P_REK_ON, 0);
  else if (n <= TRYB_OFF) rek_polec(P_REK_TRYB, n);
  else rek_polec(P_REK_WIETRZ, n - 3);
}

// Ustawienia rekuperatora z innego modułu (v0.27): zmiana od razu na ekranie, wysyłka 0,8 s po
// ostatnim naciśnięciu (przytrzymany "+" = jedno polecenie), po kolei, gdy nic innego nie czeka.
// Dopóki polecenie nie zostanie potwierdzone, nadchodzące dane nie cofają wartości na ekranie.
struct RekZdalne {
  struct Zmiana {
    int co;
    uint32_t ts;
    float v;
    uint32_t ms;  // 0 = brak
    bool wyslana;
  };
  static const int ILE = 10;
  Zmiana z[ILE] = {};
  void ustaw(int co, uint32_t ts, float v) {
    if (sync_modul.rola == M_REKUPERACJA) {
      rek.wykonaj(co, v, ts, TL("ekran"));
      return;
    }
    Zmiana *w = nullptr;
    for (auto &x : z)
      if (x.ms && x.co == co && x.ts == ts) w = &x;
    for (auto &x : z)
      if (!w && !x.ms) w = &x;
    if (!w) return;
    *w = {co, ts, v, esphome::millis() | 1, false};
    nanies(*w);
  }
  // wartość widoczna od razu (zanim przyjdzie potwierdzenie z rekuperatora)
  static void nanies(const Zmiana &x) {
    RekUst &u = rek.d.u;
    switch (x.co) {
      case P_REK_ZRODLO:
        if (rek.dod.zrodel) rek.dod.zr[x.ts] = (uint8_t) x.v;
        else u.zrodlo[x.ts] = (uint8_t) x.v;
        break;
      case P_REK_PRZEPLYW:
        #ifdef Z_REK_OT
        if (x.ts > 2) {
          rek.ot.m3h45[(x.ts - 3) & 1] = (uint8_t) x.v;
          break;
        }
        #endif
        u.przeplyw[x.ts] = (int16_t) x.v;
        break;
      case P_REK_BOOST_WL: u.boost_wl = x.v != 0; break;
      case P_REK_PROG_BOOST: u.prog_boost = x.v; break;
      case P_REK_PROG_OBL: u.prog_obl = x.v; break;
    }
  }
  void po_danych() {  // nowe dane z sieci: zmiany jeszcze niepotwierdzone zostają na ekranie
    for (auto &x : z)
      if (x.ms) nanies(x);
  }
  // co 200 ms
  void petla() {
    const uint32_t ms = esphome::millis();
    for (auto &x : z) {
      if (!x.ms) continue;
      if (x.wyslana) {
        if (!sync_modul.wysyla()) x.ms = 0;  // potwierdzone albo odrzucone - dalej pokazują dane z sieci
        continue;
      }
      if (ms - x.ms < 800 || sync_modul.wysyla()) continue;
      x.wyslana = true;
      sync_modul.polec(x.co, x.v, x.ts);
      if (!sync_modul.wysyla()) x.ms = 0;  // brak połączenia - komunikat pokazał polec()
      return;  // jedno na raz
    }
  }
};
inline RekZdalne rek_zdalne;

// numer źródła punktu i nazwy źródeł: rekuperatora w sieci (ESP32 bez ekranu) albo tego programu
inline const char *rek_zr_txt[REK_ZRODEL_MAX] = {"-", "?", "?", "?", "?", "?", "?", "?", "?", "?", "?", "?"};  // lista wyboru w ustawieniach (odświeżana w rek_zrodlo)
inline int rek_zrodel() { return rek.dod.zrodel ? rek.dod.zrodel : ZRODEL; }
inline int rek_zrodlo(int p) {
  for (int i = 0; i < REK_ZRODEL_MAX; i++)
    rek_zr_txt[i] = rek.dod.zrodel ? (i < rek.dod.zrodel ? rek.dod.nazwy[i] : "?") : (i < ZRODEL ? ZRODLO_TXT[i] : "?");
  return rek.dod.zrodel ? rek.dod.zr[p] : rek.d.u.zrodlo[p];
}



// ---------------------------------------------------------------------
//  Strona podrzędna
// ---------------------------------------------------------------------
// nagłówek ekranu podrzędnego (Wroc, tytuł); wykres baterii go chowa, żeby zająć cały ekran
inline lv_obj_t *odsw_rzad() { return kui.odsw ? lv_obj_get_parent(kui.odsw) : nullptr; }
inline void wyk_zwolnij();
inline void usun_podrzedna(lv_obj_t *lista) {
  duzy.zamknij();
  if (!kui.otwarty) return;
  if (kui.wykres) wyk_zwolnij(), wyk_widok.zwolnij();
  kui.otwarty = 0;
  for (auto &o : kui.a) o = nullptr;
  for (auto &o : kui.zal) o = nullptr;
  for (auto &o : kui.wart) o = nullptr;
  for (auto &o : kui.okres) o = nullptr;
  for (auto &t : kui.tab)
    for (auto &o : t) o = nullptr;
  kui.bar = kui.wykres = kui.klaw = nullptr;
  lv_obj_clean(lista);
  if (odsw_rzad()) lv_obj_remove_flag(odsw_rzad(), LV_OBJ_FLAG_HIDDEN);
}

inline void dodaj_do(esphome::number::Number *n, float o) {
  if (!n) return;
  float v = std::min(n->traits.get_max_value(), std::max(n->traits.get_min_value(), n->state + o));
  n->make_call().set_value(v).perform();
}
// podgląd: przyciski zmieniające dane pieca pokazują tylko komunikat
inline bool zablokowane() {
  if (!sync_modul.podglad) return false;
  if (kui.akcja) kui.akcja(A_ZABLOKOWANE);
  return true;
}
inline int dane(lv_event_t *e) { return (int) (intptr_t) lv_event_get_user_data(e); }
inline void wpis_cb(lv_event_t *e) { dodaj_do(kui.wpis, dane(e)); }
inline void porcja_cb(lv_event_t *e) {
  if (zablokowane()) return;
  auto *n = kui.porcja[koc.ust.metoda == 1];
  if (!n) return;
  dodaj_do(n, roundf((n->state + dane(e) / 10.0f) * 10) / 10 - n->state);
  koc.zmiana = true;
}
inline void porcja_tn_cb(lv_event_t *) {
  kui.porcja_zapisz = !kui.porcja_zapisz;
  koc.zmiana = true;
}
inline void pop_cb(lv_event_t *e) { dodaj_do(kui.pop_wpis, dane(e) / 10.0f); }
inline void kal_cb(lv_event_t *e) {
  if (zablokowane()) return;
  koc.kal_zapis = 0;
  koc.kal_gram = std::min(20000.0f, std::max(0.0f, koc.kal_gram + dane(e)));
  koc.zmiana = true;
}
inline void wpis_ustaw_cb(lv_event_t *e) {
  int kg = dane(e);
  float v = kg ? kg : roundf(koc.ust.zasobnik_poj - std::max(0.0f, koc.s->zasobnik_kg));  // 0 = "do pełna"
  if (kui.wpis) kui.wpis->make_call().set_value(std::min(1000.0f, std::max(0.0f, v))).perform();
}
inline void zeruj_cb(lv_event_t *e) { if (!zablokowane()) koc.reset_licznika(dane(e)); }
// lista na ekranie odpowiada numerom załadunków z chwili otwarcia, dlatego po
// usunięciu jednego przyciski "Usun" działają dopiero po ponownym otwarciu ekranu
inline bool zal_zmienione = false;
inline void usun_zal_cb(lv_event_t *e) {
  if (zal_zmienione) return;
  int i = dane(e);
  if (sync_modul.podglad) {
    if (!koc.s->zal[i].ts) return;
    sync_modul.polec(P_USUN_ZASYP, 0, koc.s->zal[i].ts);
    if (!sync_modul.wysyla()) return;
  }
  zal_zmienione = true;
  lv_label_set_text(kui.zal[i], "usuniety - otworz ekran ponownie,\nzeby usunac nastepny");
  koc.usun_zaladunek(i);  // na podglądzie nic nie robi - usuwa piec
}

// rząd "-duzo -malo [wartosc] +malo +duzo"; zwraca napis wartości
inline lv_obj_t *u_wpis(lv_obj_t *k, lv_event_cb_t cb, int malo, int duzo, const char *const T[4]) {
  lv_obj_t *r = u_rzad(k, 34);
  const int D[4] = {-duzo, -malo, malo, duzo};
  lv_obj_t *w = nullptr;
  for (int i = 0; i < 4; i++) {
    if (i == 2) {
      w = u_napis(r, "--", &lv_font_montserrat_20, 0xFFFFFF);
      lv_obj_set_width(w, 10);
      lv_obj_set_flex_grow(w, 2);
      lv_obj_set_style_text_align(w, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_t *b = u_przycisk(r, T[i], cb, LV_EVENT_SHORT_CLICKED, D[i]);
    lv_obj_add_event_cb(b, cb, LV_EVENT_LONG_PRESSED_REPEAT, (void *) (intptr_t) D[i]);
    lv_obj_set_flex_grow(b, 1);
  }
  return w;
}

inline void buduj_zasyp(lv_obj_t *l) {  // ekran "Wegiel"
  const lv_font_t *F12 = &lv_font_montserrat_12, *F20 = &lv_font_montserrat_20;
  lv_obj_t *k = u_karta(l, "ZASOBNIK", 0x8AB4F8);
  kui.a[0] = u_napis(k, "--", F20, 0xFFFFFF);
  kui.bar = u_pasek(k, 8);
  kui.a[1] = u_opis(k, "", 0xC8D0D8);

  k = u_karta(l, "ZASYP", 0x9BE38F);
  static const char *const T1[4] = {"-5", "-1", "+1", "+5"};
  kui.a[2] = u_wpis(k, wpis_cb, 1, 5, T1);
  lv_obj_t *r = u_rzad(k, 32);
  static const char *const T2[4] = {"25 kg", "50 kg", "100 kg", "Do pelna"};
  static const int V2[4] = {25, 50, 100, 0};
  for (int i = 0; i < 4; i++) lv_obj_set_flex_grow(u_przycisk(r, T2[i], wpis_ustaw_cb, LV_EVENT_CLICKED, V2[i]), 1);
  u_przycisk_szer(k, LV_SYMBOL_OK " Dodaj zaladunek", LV_EVENT_CLICKED, A_DODAJ_PYTAJ, 0x2E7D32);
  u_przycisk_szer(k, "Ustaw jako stan zasobnika (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_USTAW_STAN, 0, F12);
  u_opis(k, "Dodaj = dosypany wegiel. Ustaw jako stan = korekta, gdy wiesz, ile wegla jest.");

  zal_zmienione = false;
  k = u_karta(l, "ZALADUNKI  (Usun - przytrzymaj)", 0x9BE38F);
  bool sa = false;
  for (int i = 0; i < KOC_ZAL; i++) {
    if (koc.s->zal[i].kg <= 0) continue;
    sa = true;
    r = u_rzad(k, 38, &st_wiersz);
    lv_obj_t *t = kui.zal[i] = u_napis(r, "", F12, 0xE0E6EC);
    lv_obj_set_width(t, 10);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_set_width(u_przycisk(r, "Usun", usun_zal_cb, LV_EVENT_LONG_PRESSED, i, 0xB23A3A, F12), 56);
  }
  if (!sa) u_opis(k, "Brak zapisanych zaladunkow");
}

// "Dodaj zaladunek" pyta, co z tym, co pokazuje licznik (v0.72)
inline bool licznik_minus() { return koc.s->zasobnik_kg < -0.05f; }
// porcja z poprzedniego zasypu różni się od używanej o mniej niż 20% - domyślnie do zapisania
inline bool porcja_pewna() {
  const float w = koc.zasyp_wynik(), b = koc.ust.metoda == 1 ? koc.ust.g_imp : koc.ust.g_s;
  return !std::isnan(w) && b > 0 && fabsf(w - b) < 0.2f * b;
}
inline void buduj_dodaj(lv_obj_t *l) {
  const float kg = kui.wpis ? kui.wpis->state : 0, stan = koc.s->zasobnik_kg;
  kui.porcja_zapisz = porcja_pewna();
  u_napis(l, esphome::str_sprintf("Zasyp %.0f kg. Licznik pokazuje %.1f kg.", kg, fabsf(stan) < 0.05f ? 0.0f : stan).c_str(), &lv_font_montserrat_14, 0xFFFFFF);
  u_przycisk_szer(l, (TL("Zasobnik byl pusty:  ") + koc_kg(kg)).c_str(), LV_EVENT_CLICKED, A_DODAJ_PUSTY, 0x2E7D32);
  if (licznik_minus()) u_przycisk_szer(l, (TL("Odejmij od zasypu:  ") + koc_kg(koc.po_zasypie(kg, true))).c_str(), LV_EVENT_CLICKED, A_DODAJ_MINUS);
  else u_przycisk_szer(l, (TL("Dodaj do reszty:  ") + koc_kg(koc.po_zasypie(kg))).c_str(), LV_EVENT_CLICKED, A_DODAJ);
  u_opis(l, licznik_minus() ? "Odejmij, gdy wegiel wsypano wczesniej i podajnik juz z niego bral."
                            : "Do reszty, gdy w zasobniku zostalo jeszcze troche wegla.");
  const float w = koc.zasyp_wynik();
  if (std::isnan(w)) return;
  const bool imp = koc.ust.metoda == 1;
  u_opis(l, esphome::str_sprintf(imp ? "Gdy byl pusty: porcja %.1f g (bylo %.1f g)" : "Gdy byl pusty: %.1f g/s (bylo %.1f g/s)", w,
                                 imp ? koc.ust.g_imp : koc.ust.g_s).c_str(), porcja_pewna() ? 0x8FD3FF : 0xFFD166);
  lv_obj_t *b = u_przycisk_szer(l, "", LV_EVENT_CLICKED, 0, 0, &lv_font_montserrat_12);
  lv_obj_remove_event_cb(b, akcja_cb);
  lv_obj_add_event_cb(b, porcja_tn_cb, LV_EVENT_CLICKED, nullptr);
  kui.a[0] = lv_obj_get_child(b, 0);
}
inline void odswiez_dodaj() { u_txt(kui.a[0], std::string(TL("Zapisz nowa porcje: ")) + TL(NIE_TAK[kui.porcja_zapisz])); }

inline void buduj_popiol(lv_obj_t *l) {
  lv_obj_t *k = u_karta(l, "POPIELNIK", 0xC8D0D8);
  kui.a[3] = u_napis(k, "--", &lv_font_montserrat_20, 0xFFFFFF);
  kui.a[4] = u_opis(k, "", 0xC8D0D8);
  u_opis(k, "Zwazony popiol (wyliczy % popiolu z wegla):");
  static const char *const T3[4] = {"-1", "-0.1", "+0.1", "+1"};
  kui.a[5] = u_wpis(k, pop_cb, 1, 10, T3);
  u_przycisk_szer(k, LV_SYMBOL_OK " Zapisz zwazony", LV_EVENT_CLICKED, A_POPIOL_ZWAZONY, 0x2E7D32);
  u_przycisk_szer(k, "Oprozniony bez wazenia (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_POPIOL_PUSTY, 0, &lv_font_montserrat_12);
}

// ---------------------------------------------------------------------
//  Wykres spalania: słupki dzień + noc rysowane wprost na ekranie (bez
//  elementów LVGL na każdy słupek i napis - to oszczędza RAM).
//  24h i 3d = co 1 h, 7d = co 3 h, 30d = dzień i noc obok siebie.
//  Dotknięcie słupka pokazuje jego wartość.
// ---------------------------------------------------------------------
static const char *const OKRES_TXT[4] = {"24h", "3d", "7d", "30d"};
static const int OKRES_KROK[4] = {1, 1, 3, 24};     // godzin w słupku
static const int OKRES_ILE[4] = {24, 72, 56, 30};   // słupków (30d: w każdym dzień i noc)
static const int SLUPKOW = 72;
static const int WYK_L = 28, WYK_P = 4, WYK_G = 6, WYK_D = 18;  // marginesy na podziałki

struct Slupek {
  float dzien, noc;
  bool jest;
  bool jest_w, jest_p;   // temperatury: woda, powrót
  float woda, powrot;    // średnie
  uint32_t pompa;        // praca pompy, s
};
struct Wykres {
  Slupek s[SLUPKOW];
  int32_t od;      // numer pierwszej godziny pierwszego słupka
  int ile, krok;
  bool temp;       // wykres temperatur zamiast węgla
  bool akw;        // wykres akwarium (jedna linia)
  float od_t, do_t;  // dozwolony zakres temperatury (akwarium), 0 = bez linii
  float min, max;  // skala: kg albo °C
  float podz;      // co ile linia
  int wybrany;
};
// v0.42: tylko przy widocznym wykresie (Ustawienia -> RAM); bez niego stały pusty wykres we flashu
static const Wykres WYK_PUSTY{};
inline std::unique_ptr<Wykres> wyk_p;
inline const Wykres &wyk() { return wyk_p ? *wyk_p : WYK_PUSTY; }
// Ok. 1,8 kB. Bez wolnej pamięci zwykłe make_unique kończy się restartem (kocioł, 0.84), a tak zostaje stary wykres.
inline std::unique_ptr<Wykres> wyk_roboczy() {
  if (heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < 6000) return nullptr;
  return std::unique_ptr<Wykres>(new (std::nothrow) Wykres{});
}
// zapamiętuje nowo policzony wykres; true = zmienił się i trzeba go narysować
inline bool wyk_nowy(std::unique_ptr<Wykres> &n) {
  if (wyk_p && memcmp(n.get(), wyk_p.get(), sizeof(Wykres)) == 0) return false;
  wyk_p = std::move(n);
  return true;
}
inline void wyk_zwolnij() {
  if (pogoda::oszcz.ma(pogoda::O_WYKRES)) wyk_p.reset();
  else if (wyk_p) wyk_p->ile = 0;
}
inline int wyk_okres = 0, wyk_wybrany = -1;
inline bool wyk_temp = false;

// dzień tygodnia / data z numeru dnia od 1970 (czas lokalny)
inline const char *dzien_tyg(int32_t d) {
  static const char *const DNI[7] = {"nd", "pn", "wt", "sr", "cz", "pt", "sb"};
  return TL(DNI[(d + 4) % 7]);
}
inline std::string data_dnia(int32_t d) {
  time_t t = (time_t) d * 86400;
  struct tm a;
  gmtime_r(&t, &a);
  return esphome::str_sprintf("%d.%02d", a.tm_mday, a.tm_mon + 1);
}

// czujnik pokazywanego modułu (akwarium albo rekuperacja)
struct Punkt {
  const char *nazwa;
  bool jest;
  float t, od, po;  // teraz i dozwolony zakres (od = po: bez zakresu)
};
inline Punkt punkt(int i) {
  if (i == 16) return {sync_modul.obce.glowny < 0 ? "" : sync_modul.obce.c[sync_modul.obce.glowny].n, true, NAN, 0, 0};  // moduł zdalny
  if (i >= 8) return {pogoda::NAZWY[i - 8], true, kui.wt[i - 8], 0, 0};  // własny czujnik (8 + numer)
  if (i == REK_CIS && kui.co == V_REKUPERACJA) return {"Cisnienie", !std::isnan(rek.dod.bmp_p), rek.dod.bmp_p, 0, 0};
  #ifdef Z_REK_OT
  if (i >= REK_OT0 && kui.co == V_REKUPERACJA) {
    static const char *const N[REK_OT_ILE] = {"Cisn. nawiewu", "Cisn. wywiewu", "Przeplyw nawiewu"};
    const int16_t v = rek.ot_jest(esphome::millis()) ? rek_ot_punkt(rek.ot, i - REK_OT0) : INT16_MIN;
    return {N[i - REK_OT0], v != INT16_MIN, v == INT16_MIN ? NAN : (float) v, 0, 0};
  }
  #endif
  i &= 3;
  if (kui.co == V_REKUPERACJA) return {PUNKT_TXT[i], rek.czujnik(i) >= 0, rek.d.p[i].t, 0, 0};
  const AkwCzujnik &c = akw.d.c[i];
  return {c.nazwa, (bool) c.jest, c.t, c.pilnowany ? akw.d.prog_min : 0, c.pilnowany ? akw.d.prog_max : 0};
}
#ifdef Z_REK_OT
static const int REK_OSTATNI = REK_OT0 + REK_OT_ILE - 1;
#else
static const int REK_OSTATNI = REK_CIS;
#endif
inline bool wyk_cisnienie() { return kui.co == V_REKUPERACJA && kui.akw_cz >= REK_CIS && kui.akw_cz <= REK_OSTATNI; }  // wartości x10, bez stopni
inline uint8_t rola_widoku() { return kui.co == V_REKUPERACJA ? M_REKUPERACJA : kui.co == V_AKWARIUM ? M_AKWARIUM : kui.co == V_KOCIOL ? M_KOCIOL : M_ROL; }

// temperatura jednego czujnika z 24 h / 3 dni / 7 dni
inline void licz_wykres_akw(Wykres &w) {
  memset(&w, 0, sizeof(w));
  const AkwHist &h = akw.h;
  const Punkt c = punkt(kui.akw_cz);
  const int okres = std::min(wyk_okres, 2);
  w.krok = OKRES_KROK[okres];
  w.ile = OKRES_ILE[okres];
  w.wybrany = wyk_wybrany;
  w.temp = w.akw = true;
  const int32_t teraz = koc.czas_ok ? godzina_lokalna(koc.teraz) : 0;
  w.od = (teraz / w.krok - w.ile + 1) * w.krok;
  const bool cis = wyk_cisnienie();
  float lo = 9999, hi = -999;
  for (int i = 0; i < w.ile && h.czujnik == kui.akw_cz && teraz > 0; i++) {
    int32_t suma = 0;
    int n = 0;
    for (int32_t g = w.od + i * w.krok; g < w.od + (i + 1) * w.krok; g++) {
      int32_t j = AKW_GODZ - 1 - (h.ost - g);
      if (j < 0 || j >= AKW_GODZ || h.t[j] == AKW_BRAK) continue;
      suma += h.t[j];
      n++;
    }
    if (!n) continue;
    w.s[i].jest_w = true;
    w.s[i].woda = roundf(suma / (cis ? 1.0f : 10.0f) / n) / 10;
    lo = std::min(lo, w.s[i].woda);
    hi = std::max(hi, w.s[i].woda);
  }
  if (c.po > c.od) {
    w.od_t = c.od;
    w.do_t = c.po;
    lo = std::min(lo, w.od_t);
    hi = std::max(hi, w.do_t);
  }
  const bool ot = cis && kui.akw_cz > REK_CIS;
  if (lo > hi) lo = ot ? 0 : cis ? 1000 : 20, hi = ot ? 100 : cis ? 1020 : 24;
  w.podz = hi - lo <= 3.5f ? 1 : hi - lo <= 7 ? 2 : hi - lo <= 18 ? 5 : 10;
  if (ot) w.podz = hi - lo <= 40 ? 10 : hi - lo <= 80 ? 20 : hi - lo <= 200 ? 50 : 100;
  w.min = floorf(lo / w.podz) * w.podz;
  w.max = std::max(w.min + 2 * w.podz, ceilf(hi / w.podz) * w.podz);
}

inline void licz_wykres(Wykres &w) {
  memset(&w, 0, sizeof(w));
  const Kociol &k = koc;
  w.krok = OKRES_KROK[wyk_okres];
  w.ile = OKRES_ILE[wyk_okres];
  w.wybrany = wyk_wybrany;
  int32_t teraz = k.g->ost;
  w.temp = wyk_temp;
  // słupki od pełnych godzin 0, 3, 6...; dobowe wg doby pieca (od rana do rana)
  w.od = (w.krok == 24 ? k.dzis() - w.ile + 1 : teraz / w.krok - w.ile + 1) * w.krok;
  float mx = 0;
  for (int i = 0; i < w.ile && teraz > 0; i++) {
    Slupek &s = w.s[i];
    int32_t p = w.od + i * w.krok;
    if (w.krok == 24) {
      s.jest = k.jest_dzien(p / 24);
      s.noc = k.noc_dnia(p / 24);
      s.dzien = std::max(0.0f, k.kg_dnia(p / 24) - s.noc);
    } else {
      for (int32_t n = p; n < p + w.krok; n++) {
        if (!k.jest_godzina(n)) continue;
        s.jest = true;
        (k.noc(n % 24) ? s.noc : s.dzien) += k.kg_godziny(n);
      }
    }
    mx = std::max(mx, w.krok == 24 ? std::max(s.dzien, s.noc) : s.dzien + s.noc);
  }
  if (w.temp) {
    // historia temperatur ma numery godzin od 1970 w UTC, a wykres w czasie lokalnym
    const int32_t roznica = teraz - (int32_t) (k.teraz / 3600);
    const int przes = w.krok == 24 ? k.ust.dzien_od : 0;
    float lo = 999, hi = -999;
    for (int i = 0; i < w.ile && teraz > 0; i++) {
      Slupek &s = w.s[i];
      int32_t p = w.od + i * w.krok + przes;
      for (int32_t n = p; n < p + w.krok; n++)
        if (k.jest_godzina(n)) s.pompa += k.g->pompa[n % KOC_GODZ];
      auto temp = [&](int co, int ds, bool &jest, float &v) {
        if (sync_modul.podglad) {
          jest = sync_modul.temperatura(co, p, w.krok, v);
        } else if (ds >= 0) {
          auto x = pogoda::historia.zapytaj(pogoda::DS_PIERWSZY + ds, p - roznica, p - roznica + w.krok);
          jest = x.t_ok;
          v = x.tavg;
        }
        if (!jest) return;
        v = roundf(v * 10) / 10;
        lo = std::min(lo, v);
        hi = std::max(hi, v);
      };
      temp(0, k.ust.ds_woda, s.jest_w, s.woda);
      temp(1, k.ust.ds_powrot, s.jest_p, s.powrot);
    }
    if (lo > hi) lo = 20, hi = 60;
    w.podz = hi - lo > 35 ? 20 : 10;
    w.min = floorf(lo / w.podz) * w.podz;
    w.max = std::max(w.min + 2 * w.podz, ceilf(hi / w.podz) * w.podz);
    return;
  }
  // okrągła podziałka, 2-4 linie
  static const float P[] = {0.05f, 0.1f, 0.2f, 0.5f, 1, 2, 5, 10, 20, 50};
  w.podz = 100;
  for (float p : P)
    if (mx <= 4 * p) {
      w.podz = p;
      break;
    }
  w.max = w.podz * std::max(2.0f, ceilf(mx / w.podz - 0.001f));
}

inline void wyk_prost(lv_layer_t *l, int x1, int y1, int x2, int y2, uint32_t kolor) {
  if (x2 < x1 || y2 < y1) return;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = barwa(kolor);
  lv_area_t a = {x1, y1, x2, y2};
  lv_draw_rect(l, &d, &a);
}
inline void wyk_napis(lv_layer_t *l, int x, int y, int szer, lv_text_align_t wyr, const char *t, uint32_t kolor) {
  lv_draw_label_dsc_t d;
  lv_draw_label_dsc_init(&d);
  d.text = TL(t);
  d.text_local = 1;  // tekst ze stosu - LVGL robi sobie kopię
  d.font = &lv_font_montserrat_12;
  d.color = barwa(kolor);
  d.align = wyr;
  lv_area_t a = {x, y, x + szer - 1, y + 14};
  lv_draw_label(l, &d, &a);
}

inline void wykres_rysuj(lv_event_t *e) {
  lv_obj_t *o = lv_event_get_target_obj(e);
  lv_layer_t *l = lv_event_get_layer(e);
  const Wykres &w = wyk();
  if (w.ile <= 0 || w.max <= w.min) return;
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  const int x0 = a.x1 + WYK_L, x1 = a.x2 - WYK_P, y0 = a.y1 + WYK_G, y1 = a.y2 - WYK_D;
  const float sx = (float) (x1 - x0 + 1) / w.ile, sy = (y1 - y0) / (w.max - w.min);
  char t[16];

  // skala kg albo °C
  for (int i = 0; i * w.podz <= w.max - w.min + 0.001f; i++) {
    int y = y1 - (int) lroundf(i * w.podz * sy);
    wyk_prost(l, x0, y, x1, y, i ? 0x2C3642 : 0x56606B);
    snprintf(t, sizeof(t), w.podz < 0.1f ? "%.2f" : w.podz < 1 ? "%.1f" : "%.0f", w.min + i * w.podz);
    wyk_napis(l, a.x1, y - 7, w.max >= 1000 ? WYK_L + 4 : WYK_L - 4, LV_TEXT_ALIGN_RIGHT, t, 0x8A949E);
  }

  // podziałka czasu: kreski i napisy na granicach słupków
  auto os = [&](int x, bool mocna) { wyk_prost(l, x, mocna ? y0 : y1, x, y1 + 3, mocna ? 0x56606B : 0x8A949E); };
  auto pod_osia = [&](int srodek, const char *n) {
    int lewo = std::max<int>(a.x1 + WYK_L - 8, std::min<int>(srodek - 22, a.x2 - 43));
    wyk_napis(l, lewo, a.y2 - 13, 44, LV_TEXT_ALIGN_CENTER, n, 0x8A949E);
  };
  for (int i = 0; i < w.ile; i++) {
    int32_t g = w.od + i * w.krok;
    int h = g % 24, x = x0 + (int) (i * sx);
    if (w.krok == 1 && w.ile <= 24 && h % 4 == 0) {
      os(x, h == 0 && i > 0);
      snprintf(t, sizeof(t), "%d:00", h);
      if (x - x0 >= 24 || i == 0) pod_osia(x, t);  // przy samym brzegu napis nachodziłby na następny
    } else if (w.krok == 1 && w.ile > 24 && h % 12 == 0) {
      os(x, h == 0 && i > 0);
      if (h == 0) snprintf(t, sizeof(t), "%s %d", dzien_tyg(g / 24), atoi(data_dnia(g / 24).c_str()));
      else snprintf(t, sizeof(t), "12:00");
      pod_osia(x, t);
    } else if (w.krok == 3) {
      if (h == 0) os(x, i > 0);
      if (h == 12) pod_osia(x, dzien_tyg(g / 24));  // nazwa pod środkiem dnia
    } else if (w.krok == 24 && (w.ile - 1 - i) % 5 == 0) {
      os(x + (int) (sx / 2), false);
      pod_osia(x + (int) (sx / 2), data_dnia(g / 24).c_str());
    }
  }

  if (w.do_t > w.od_t)  // granice dozwolonego zakresu
    for (float v : {w.od_t, w.do_t}) {
      int y = y1 - (int) lroundf((v - w.min) * sy);
      for (int x = x0; x < x1; x += 8) wyk_prost(l, x, y, x + 4, y, 0xFFD166);
    }

  for (int i = 0; i < w.ile; i++) {
    const Slupek &s = w.s[i];
    const bool waskie = sx < 6;  // dużo słupków: odstęp 1 punkt zamiast 2
    int xa = x0 + (int) (i * sx) + (waskie ? 0 : 1), xb = x0 + (int) ((i + 1) * sx) - (waskie ? 2 : 1);
    if (i == w.wybrany) wyk_prost(l, xa - 1, y0, xb + 1, y1 - 1, 0x2C3846);
    if (w.temp) {  // pompa: słupek na dole, pełna wysokość (1/4 wykresu) = pracowała cały czas
      int h = (int) lroundf((y1 - y0) / 4.0f * s.pompa / (w.krok * 3600.0f));
      if (s.pompa && h < 2) h = 2;
      wyk_prost(l, xa, y1 - h, xb, y1 - 1, 0x60C060);
      continue;
    }
    if (!s.jest) continue;
    if (w.krok == 24) {  // doba: z lewej dzień, z prawej noc
      const int xs = (xa + xb) / 2;
      wyk_prost(l, xa, y1 - (int) lroundf(s.dzien * sy), xs, y1 - 1, 0xFF7A59);
      wyk_prost(l, xs + 1, y1 - (int) lroundf(s.noc * sy), xb, y1 - 1, 0x4FA3FF);
      continue;
    }
    // na dole noc, nad nią dzień
    int yn = y1 - (int) lroundf(s.noc * sy), yd = y1 - (int) lroundf((s.noc + s.dzien) * sy);
    wyk_prost(l, xa, yn, xb, y1 - 1, 0x4FA3FF);
    wyk_prost(l, xa, yd, xb, yn - 1, 0xFF7A59);
  }
  if (!w.temp) return;
  for (int c = 0; c < 2; c++) {  // linie: powrót, na wierzchu woda
    lv_draw_line_dsc_t d;
    lv_draw_line_dsc_init(&d);
    d.width = 2;
    d.color = barwa(c ? 0xFF7A59 : 0x4FA3FF);
    bool byl = false;
    for (int i = 0; i < w.ile; i++) {
      const Slupek &s = w.s[i];
      if (!(c ? s.jest_w : s.jest_p)) {
        byl = false;
        continue;
      }
      d.p2.x = x0 + (int) ((i + 0.5f) * sx);
      d.p2.y = y1 - (int) lroundf(((c ? s.woda : s.powrot) - w.min) * sy);
      if (byl) lv_draw_line(l, &d);
      else wyk_prost(l, d.p2.x - 1, d.p2.y - 1, d.p2.x + 1, d.p2.y + 1, c ? 0xFF7A59 : 0x4FA3FF);
      d.p1 = d.p2;
      byl = true;
    }
  }
}

// Mały wykres na ekranie głównym: ostatnie 24 h, słupki węgla (noc + dzień) albo linia temperatury
inline void mini_rysuj(lv_event_t *e) {
  lv_layer_t *l = lv_event_get_layer(e);
  const Wykres &w = wyk();
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  const int x0 = a.x1 + 6, x1 = a.x2 - 6, y0 = a.y1 + 5 + lv_font_get_line_height(&lv_font_montserrat_12), y1 = a.y2 - 6;
  wyk_prost(l, x0, y1, x1, y1, 0x56606B);
  if (w.ile <= 0 || w.max <= w.min) return;
  float lo = 0, hi = 0;  // skala do największego słupka, dla temperatury od najniższej
  if (w.temp) {
    lo = 999, hi = -999;
    for (int i = 0; i < w.ile; i++)
      if (w.s[i].jest_w) lo = std::min(lo, w.s[i].woda), hi = std::max(hi, w.s[i].woda);
    if (lo > hi) return;
    const float zapas = std::max(0.2f, (1 - (hi - lo)) / 2);  // mała zmiana nie ma wyglądać na dużą
    lo -= zapas;
    hi += zapas;
  } else {
    for (int i = 0; i < w.ile; i++) hi = std::max(hi, w.s[i].dzien + w.s[i].noc);
    if (hi <= 0) return;
  }
  const float sx = (float) (x1 - x0 + 1) / w.ile, sy = (y1 - y0) / (hi - lo);
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.width = 2;
  d.color = barwa(0xFF7A59);
  bool byl = false;
  for (int i = 0; i < w.ile; i++) {
    const Slupek &s = w.s[i];
    const int xa = x0 + (int) (i * sx), xb = x0 + (int) ((i + 1) * sx) - 2;
    if (i && (w.od + i * w.krok) % 24 == 0) wyk_prost(l, xa - 1, y0, xa - 1, y1, 0x56606B);  // północ
    if (!w.temp) {
      if (!s.jest) continue;
      int yn = y1 - (int) lroundf(s.noc * sy), yd = y1 - (int) lroundf((s.noc + s.dzien) * sy);
      wyk_prost(l, xa, yn, xb, y1 - 1, 0x4FA3FF);
      wyk_prost(l, xa, yd, xb, yn - 1, 0xFF7A59);
      continue;
    }
    if (s.jest_w) {
      d.p2.x = (xa + xb) / 2;
      d.p2.y = y1 - (int) lroundf((s.woda - lo) * sy);
      if (byl) lv_draw_line(l, &d);
      d.p1 = d.p2;
    }
    byl = s.jest_w;
  }
}
inline void mini_wyczysc() { wyk_zwolnij(); }  // bez wykresu z poprzedniego ekranu, zanim przyjdą dane
inline void odswiez_mini() {
  if (!kui.mini) return;
  if (kui.mini_ms && esphome::millis() - kui.mini_ms < 20000) return;
  const bool pierwszy = !kui.mini_ms;
  if (kui.co == V_CZUJNIKI) {
    const int nr = kui.akc[8] - A_SZCZ0;
    if (nr < 0 || nr >= pogoda::CZUJNIKI || !koc.czas_ok) return;
    kui.akw_cz = 8 + nr;
    historia_do_wykresu(nr, 8 + nr, koc.teraz, akw.h);
  } else if (kui.co == V_ZDALNE) {
    if (!sync_modul.ost_obce) return;
    kui.akw_cz = akw.h.czujnik = 16;
    akw.h.ost = sync_modul.obce.ost;
    for (auto &x : akw.h.t) x = AKW_BRAK;
    for (int i = 0; i < 24; i++)
      if (sync_modul.obce.hist[i] != SYNC_BRAK) akw.h.t[AKW_GODZ - 24 + i] = sync_modul.obce.hist[i] * 10;
  } else if (!sync_modul.swieze(M_AKWARIUM)) {
    return;
  } else {  // pilnowany czujnik, a gdy żaden nie jest nazwany - pierwszy działający
    int nr = -1;
    for (int i = 3; i >= 0; i--)
      if (akw.d.c[i].jest && (nr < 0 || akw.d.c[i].pilnowany || !akw.d.c[nr].pilnowany)) nr = i;
    if (nr < 0) return;
    kui.akw_cz = nr;
    if (sync_modul.rola == M_AKWARIUM) {
      if (!koc.czas_ok) return;
      historia_do_wykresu(pogoda::DS_PIERWSZY + nr, nr, koc.teraz, akw.h);
    } else if (akw.h.czujnik != nr || !akw.h.ost) {
      return;  // dane dopiero przyjdą z modułu
    }
  }
  kui.mini_ms = std::max<uint32_t>(1, esphome::millis());
  // te same obliczenia co na dużym wykresie, zawsze 24 h
  const int okres = wyk_okres, wybrany = wyk_wybrany;
  const bool temp = wyk_temp;
  wyk_okres = 0;
  wyk_wybrany = -1;
  wyk_temp = false;
  auto robocza = wyk_roboczy();
  if (!robocza) {
    wyk_okres = okres, wyk_wybrany = wybrany, wyk_temp = temp;
    return;
  }
  Wykres &n = *robocza;
  licz_wykres_akw(n);
  wyk_okres = okres;
  wyk_wybrany = wybrany;
  wyk_temp = temp;
  float lo = 999, hi = -999;
  for (int i = 0; i < n.ile; i++)
    if (n.s[i].jest_w) lo = std::min(lo, n.s[i].woda), hi = std::max(hi, n.s[i].woda);
  u_txt(kui.mini_l, std::string(TL(punkt(kui.akw_cz).nazwa)) + ", 24 h");
  u_txt(kui.mini_p, lo > hi ? std::string("--") : esphome::str_sprintf("%.1f - %.1f°", lo, hi));
  if (wyk_nowy(robocza) || pierwszy) lv_obj_invalidate(kui.mini);
}

inline void odswiez_podrzedna();
inline void wykres_dotyk(lv_event_t *e) {
  lv_indev_t *d = lv_indev_active();
  if (!d || !kui.wykres || wyk().ile <= 0) return;
  lv_point_t p;
  lv_indev_get_point(d, &p);
  lv_area_t a;
  lv_obj_get_coords(kui.wykres, &a);
  int x = p.x - a.x1 - WYK_L, szer = lv_area_get_width(&a) - WYK_L - WYK_P;
  int i = x < 0 || szer <= 0 ? -1 : x * wyk().ile / szer;
  wyk_wybrany = i >= wyk().ile || i == wyk_wybrany ? -1 : i;  // drugi raz ten sam = powrót do podsumowania
  odswiez_podrzedna();
}
inline void okres_cb(lv_event_t *e) {
  if (dane(e) == 4) wyk_temp = !wyk_temp;
  else wyk_okres = dane(e);
  wyk_wybrany = -1;
  odswiez_podrzedna();
}

// tabela: kolumny to wielowierszowe napisy obok siebie (mało elementów = mało RAM)
inline void u_tabela(lv_obj_t *k, lv_obj_t **t, const uint8_t *szer, const uint32_t *kolory, int ile) {
  lv_obj_t *r = u_pole(k, &st_pusty);
  lv_obj_set_size(r, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
  lv_obj_remove_flag(r, LV_OBJ_FLAG_CLICKABLE);
  for (int i = 0; i < ile; i++) {
    t[i] = u_napis(r, "", &lv_font_montserrat_12, kolory[i]);
    lv_obj_set_width(t[i], 10);
    lv_obj_set_flex_grow(t[i], szer[i]);
    lv_obj_set_style_text_line_space(t[i], 4, 0);
    if (i) lv_obj_set_style_text_align(t[i], LV_TEXT_ALIGN_RIGHT, 0);
  }
}

inline void duzy_cb(lv_event_t *) { duzy.otworz(kui.wykres, kui.a[0]); }
// karta z przyciskami okresu, opisem, wykresem i legendą (a[0..3])
inline void buduj_wykres(lv_obj_t *l, int przyciskow) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  wyk_wybrany = -1;
  // karta wykresu zajmuje cały widoczny ekran
  lv_obj_t *k = u_pole(l, &st_karta);
  lv_obj_set_size(k, lv_pct(100), LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(k, LV_FLEX_FLOW_COLUMN);
  lv_obj_remove_flag(k, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_t *r = u_rzad(k, 28);
  for (int i = 0; i < przyciskow; i++) {  // ostatni: przełącznik węgiel / temperatury
    lv_obj_t *b = kui.okres[i] = u_przycisk(r, i < 4 ? OKRES_TXT[i] : "°C", okres_cb, LV_EVENT_CLICKED, i);
    lv_obj_set_height(b, 28);
    lv_obj_set_flex_grow(b, 1);
  }
  lv_obj_t *b = u_przycisk(r, "", duzy_cb, LV_EVENT_CLICKED, 0, 0x1E88E5);  // v0.48: na cały ekran
  lv_obj_add_event_cb(b, rozwin_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_set_size(b, 38, 28);
  kui.a[0] = u_napis(k, "", F12, 0xE0E6EC);
  lv_obj_t *w = kui.wykres = u_pole(k, &st_pusty);
  lv_obj_set_size(w, lv_pct(100), 114);
  lv_obj_add_event_cb(w, wykres_rysuj, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_event_cb(w, wykres_dotyk, LV_EVENT_SHORT_CLICKED, nullptr);
  r = u_rzad(k, 15);
  lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  kui.a[1] = u_napis(r, "", F12, 0xFF7A59);
  kui.a[2] = u_napis(r, "", F12, 0x4FA3FF);
  kui.a[3] = u_napis(r, "", F12, 0xC8D0D8);
}

inline lv_obj_t *u_licznik(lv_obj_t *k, int nr, lv_event_cb_t cb) {
  lv_obj_t *r = u_rzad(k, 50, &st_wiersz);
  lv_obj_t *t = u_napis(r, "", &lv_font_montserrat_12, 0xE0E6EC);
  lv_obj_set_width(t, 10);
  lv_obj_set_flex_grow(t, 1);
  lv_obj_set_width(u_przycisk(r, "Zeruj", cb, LV_EVENT_LONG_PRESSED, nr, 0xB23A3A, &lv_font_montserrat_12), 56);
  return t;
}

inline void buduj_spalanie(lv_obj_t *l) {
  const lv_font_t *F12 = &lv_font_montserrat_12;
  buduj_wykres(l, 5);
  lv_obj_t *k;
  static const uint32_t KOL[5] = {0xC8D0D8, 0xFFFFFF, 0xFF7A59, 0x4FA3FF, 0x8A949E};
  static const uint8_t S1[4] = {9, 7, 7, 7}, S2[5] = {8, 7, 7, 7, 5};
  k = u_karta(l, "PODSUMOWANIE (kg)", 0x8AB4F8);
  u_tabela(k, kui.tab[0], S1, KOL, 4);
  kui.a[4] = u_opis(k, "", 0xC8D0D8);
  static const uint32_t KOLT[5] = {0xC8D0D8, 0xFFFFFF, 0xFFD166, 0x8FD3FF, 0x8A949E};
  static const uint8_t S3[5] = {11, 6, 8, 8, 6};
  k = u_karta(l, "SREDNIE SPALANIE PIECA", 0xFFD166);
  u_tabela(k, kui.tab[2], S3, KOLT, 5);
  kui.a[5] = u_opis(k, "");
  k = u_karta(l, "OSTATNIE DNI (kg)", 0x9BE38F);
  u_tabela(k, kui.tab[1], S2, KOL, 5);
  k = u_karta(l, "LICZNIKI  (Zeruj - przytrzymaj)", 0x8AB4F8);
  for (int i = 0; i < 3; i++) kui.wart[i] = u_licznik(k, i, zeruj_cb);
  kui.wart[3] = u_licznik(k, A_ZERUJ_POMPE, akcja_cb);
  u_przycisk_szer(l, "Zeruj statystyki spalania (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_ZERUJ_STAT, 0xB23A3A, F12);
}

inline void akw_czujnik_cb(lv_event_t *e) {  // następny działający czujnik
  const int ile = kui.co == V_REKUPERACJA ? REK_OSTATNI + 1 : 4;
  for (int i = 1; i <= ile; i++) {
    int n = (kui.akw_cz + i) % ile;
    if (!punkt(n).jest) continue;
    kui.akw_cz = n;
    break;
  }
  wyk_wybrany = -1;
  odswiez_podrzedna();
}
inline void buduj_akw(lv_obj_t *l) {
  if (wyk_okres > 2) wyk_okres = 2;
  buduj_wykres(l, 3);
  lv_obj_t *b = u_przycisk_szer(l, "", LV_EVENT_CLICKED, A_AKW_WYKRES);
  lv_obj_remove_event_cb(b, akcja_cb);
  lv_obj_add_event_cb(b, akw_czujnik_cb, LV_EVENT_CLICKED, nullptr);
  kui.a[4] = lv_obj_get_child(b, 0);
  // v0.27: rekuperator w sieci - wykres od nowa (kasuje historię tego punktu w rekuperatorze)
  if (kui.co == V_REKUPERACJA && sync_modul.rola != M_REKUPERACJA)
    u_przycisk_szer(l, LV_SYMBOL_TRASH " Wyczysc wykres (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_REK_HIST_CZYSC, 0xB23A3A);
}

// harmonogram: 6 pozycji "godzina + tryb"
inline void harm_cb(lv_event_t *e) {  // nr * 4 + 0 godzina -30 min, 1 +30 min, 2 następny tryb; 100 = wł / wył
  int n = (int) (intptr_t) lv_event_get_user_data(e), i = n / 4, co = n % 4;
  if (n == 100) return rek_polec(P_REK_HARM_WL, !rek.d.u.harm_wl);
  int g = rek.d.u.harm_godz[i], t = rek.d.u.harm_tryb[i];
  if (co < 2) g = (g + (co ? 30 : -30) + 1440) % 1440;
  else t = nastepny_tryb(t, rek.piec_biegow());
  rek_polec(P_REK_HARM, t, (uint32_t) i << 16 | g);
}
inline void buduj_harm(lv_obj_t *l) {
  lv_obj_t *b = u_przycisk_szer(l, "", LV_EVENT_CLICKED, 0);
  lv_obj_remove_event_cb(b, akcja_cb);
  lv_obj_add_event_cb(b, harm_cb, LV_EVENT_CLICKED, (void *) (intptr_t) 100);
  kui.a[0] = lv_obj_get_child(b, 0);
  kui.a[1] = u_opis(l, "", 0xC8D0D8);
  for (int i = 0; i < HARM_N; i++) {
    lv_obj_t *r = u_rzad(l, 36, &st_wiersz);
    for (int j = 0; j < 2; j++) {
      lv_obj_t *p = u_przycisk(r, j ? LV_SYMBOL_PLUS : LV_SYMBOL_MINUS, harm_cb, LV_EVENT_CLICKED, i * 4 + j);
      lv_obj_set_size(p, 44, 30);
      if (j) break;
      kui.zal[i] = u_napis(r, "--:--", &lv_font_montserrat_16, 0xFFFFFF);
      lv_obj_set_width(kui.zal[i], 56);
      lv_obj_set_style_text_align(kui.zal[i], LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_t *p = u_przycisk(r, "", harm_cb, LV_EVENT_CLICKED, i * 4 + 2);
    lv_obj_set_height(p, 30);
    lv_obj_set_flex_grow(p, 1);
    kui.wart[i] = lv_obj_get_child(p, 0);
  }
  u_opis(l, "Tryb zmienia sie o podanej godzinie. Zmiana reczna dziala do nastepnej pozycji.");
}



inline void buduj_porcje(lv_obj_t *l) {  // ile węgla daje jedno podanie (albo sekunda pracy) podajnika
  const lv_font_t *F12 = &lv_font_montserrat_12;
  static const char *const T3[4] = {"-1", "-0.1", "+0.1", "+1"};
  lv_obj_t *k = u_karta(l, koc.ust.metoda == 1 ? "WEGIEL NA JEDNO PODANIE" : "WEGIEL NA SEKUNDE PRACY", 0xFFD166);
  kui.a[0] = u_wpis(k, porcja_cb, 1, 10, T3);
  u_opis(k, "Z tej liczby modul wylicza zuzycie i stan zasobnika. Zmiana zapisuje sie sama.");

  k = u_karta(l, "WYNIK Z ZASYPU", 0x8FD3FF);
  kui.a[1] = u_opis(k, "", 0xE0E6EC);
  u_przycisk_szer(k, "Zasobnik jest pusty (przytrzymaj)", LV_EVENT_LONG_PRESSED, A_ZASOB_PUSTY, 0, F12);
  u_opis(k, "Przytrzymaj, gdy wegiel sie skonczy, a jeszcze nie dosypujesz: zapisze nowa porcje i wyzeruje stan. "
            "Przy dosypywaniu modul sam o to pyta.");

  k = u_karta(l, "POMIAR NA TACKE", 0x8FD3FF);
  u_opis(k,
         "1. Podstaw tacke pod podajnik i nacisnij Start.\n2. Uruchom podajnik ze sterownika kotla (ten wegiel nie "
         "liczy sie jako spalony).\n3. Stop, zwaz wegiel, wpisz gramy i zapisz.");
  kui.a[4] = u_opis(k, "", 0xE0E6EC);
  kui.a[5] = u_przycisk_szer(k, "Start", LV_EVENT_CLICKED, A_KAL_START, 0x1E88E5);
  static const char *const T[4] = {"-100", "-10", "+10", "+100"};
  kui.a[6] = u_wpis(k, kal_cb, 10, 100, T);
  u_przycisk_szer(k, LV_SYMBOL_OK " Zapisz wynik", LV_EVENT_CLICKED, A_KAL_ZAPISZ, 0x2E7D32);
  kui.a[7] = u_opis(k, "", 0xFFD166);
}

inline void poz_cb(lv_event_t *e) {  // dane = numer pozycji * 2 + (1 = w górę)
  if (dane(e) / 2 >= kui.spis()) return;
  Pozycja &p = kui.poz[dane(e) / 2];
  if (p.przytrzymaj() && lv_event_get_code(e) != LV_EVENT_LONG_PRESSED) return;
  bool plus = dane(e) % 2;
  if (p.liczba) dodaj_do(p.liczba, (plus ? 1 : -1) * p.liczba->traits.get_step());
  if (p.liczba && p.liczba == kui.glosnosc) kui.zagraj_probke((int) p.liczba->state);
  if (p.wybor) {
    auto c = p.wybor->make_call();
    if (plus) c.select_next(true);
    else c.select_previous(true);
    c.perform();
  }
  if (p.wl) p.wl->toggle();
  if (p.u) {
    float v = p.u->get() + (plus ? 1 : -1) * p.u->krok;
    if (p.u->opcje) v = v > p.u->max ? p.u->min : v < p.u->min ? p.u->max : v;  // lista w kółko
    p.u->set(std::min(p.u->max, std::max(p.u->min, v)));
    if (sync_modul.rola == M_REKUPERACJA) rek.zmien();
    if (sync_modul.rola == M_AKWARIUM) akw.zmien();
    dzwieki.zmien();
    if (p.u->min == 1 && p.u->max == 100) kui.zagraj_probke((int) p.u->get());  // głośność ostrzeżeń
  }
  koc.zmiana = true;
}




// ---------------------------------------------------------------------
//  Odświeżanie
// ---------------------------------------------------------------------

inline std::string stopnie(float v) { return std::isnan(v) ? std::string("--") : esphome::str_sprintf("%.1f°", v); }
inline uint32_t kolor_zasobnika(float proc) {
  (void) proc;
  float d = koc.dni_do_konca();
  return koc.malo_wegla() ? 0xFF5050 : !std::isnan(d) && d < 2 * koc.ust.alarm_dni ? 0xFFD166 : 0x60C060;
}
inline float proc_zasobnika() {
  return koc.ust.zasobnik_poj > 0 ? std::max(0.0f, koc.s->zasobnik_kg) / koc.ust.zasobnik_poj * 100.0f : NAN;
}




inline void odswiez_zasyp() {
  Kociol &k = koc;
  float sr = k.srednia(), dni = k.dni_do_konca();
  u_txt(kui.a[0], koc_kg(k.s->zasobnik_kg) + esphome::str_sprintf("  z %.0f kg", k.ust.zasobnik_poj));
  u_bar(kui.bar, proc_zasobnika(), kolor_zasobnika(proc_zasobnika()));
  std::string t = std::isnan(dni) ? std::string(TL("prognoza: brak danych"))
                                  : esphome::str_sprintf("na %.1f dnia, do ", dni) + koc_data(k.nastepny_zaladunek());
  t += std::isnan(sr) ? std::string(TL("\nsrednio: brak danych"))
                      : TL("\nsrednio ") + koc_kg(sr) + TL("/dobe") +
                            (k.dni_sredniej() ? esphome::str_sprintf(" (z %d dni)", k.dni_sredniej()) : std::string(TL(" (z dzis)")));
  if (k.s->zal[0].kg > 0) t += TL("\nost. zaladunek ") + koc_data(k.s->zal[0].ts) + "  " + koc_kg(k.s->zal[0].kg);
  u_txt(kui.a[1], t);
  for (int j = 0; j < KOC_ZAL && !zal_zmienione; j++) {
    const KocZaladunek &z = k.s->zal[j];
    if (!kui.zal[j] || z.kg <= 0) continue;
    u_txt(kui.zal[j], (z.ts ? koc_data(z.ts) : std::string(TL("bez daty"))) + "   " + koc_kg(z.kg) + "\n" +
                          (z.zostalo <= 0.05f ? std::string(TL("spalony w calosci")) : TL("zostalo ") + koc_kg(z.zostalo)));
  }
  if (kui.wpis) u_txt(kui.a[2], esphome::str_sprintf("%.0f kg", kui.wpis->state));
}

inline std::string liczba_kg(float kg) { return esphome::str_sprintf(kg < 100 ? "%.2f" : "%.0f", kg); }

inline void odswiez_spalanie() {
  if (!kui.wykres) return;
  Kociol &k = koc;
  auto robocza = wyk_roboczy();
  if (!robocza) return;
  Wykres &n = *robocza;
  licz_wykres(n);
  if (wyk_nowy(robocza)) lv_obj_invalidate(kui.wykres);  // rysowanie tylko po zmianie
  for (int i = 0; i < 5; i++) {
    lv_color_t c = barwa((i == 4 ? wyk_temp : i == wyk_okres) ? 0x1E88E5 : 0x37474F);
    if (!lv_color_eq(lv_obj_get_style_bg_color(kui.okres[i], LV_PART_MAIN), c)) lv_obj_set_style_bg_color(kui.okres[i], c, 0);
  }

  float dz = 0, nc = 0;
  for (int i = 0; i < wyk().ile; i++) {
    dz += wyk().s[i].dzien;
    nc += wyk().s[i].noc;
  }
  std::string t;
  int w = wyk().wybrany;
  if (!k.czas_ok) {
    t = TL("Czekam na zegar...");
  } else if (w < 0 && wyk().temp) {
    t = TL("Temperatura wody i powrotu, praca pompy");
    if (!std::isnan(kui.o.spaliny)) t = TL("Spaliny teraz ") + esphome::str_sprintf("%.0f°. ", kui.o.spaliny) + TL("Woda, powrot, pompa");
  } else if (w < 0) {
    static const char *const CO[4] = {"kg na godzine", "kg na godzine", "kg na 3 godziny", "kg w dzien i w nocy"};
    t = std::string(TL(CO[wyk_okres])) + TL(", razem ") + koc_kg(dz + nc);
  } else {
    int32_t g = wyk().od + w * wyk().krok;
    const Slupek &s = wyk().s[w];
    t = std::string(dzien_tyg(g / 24)) + " ";
    t += wyk().krok == 24 ? data_dnia(g / 24) : esphome::str_sprintf("%d:00-%d:00", (int) (g % 24), (int) (g % 24 + wyk().krok));
    if (wyk().temp) {
      t += s.jest_w ? esphome::str_sprintf("  %.1f°", s.woda) : std::string("  --");
      t += s.jest_p ? esphome::str_sprintf(" / %.1f°", s.powrot) : std::string(" / --");
      t += s.pompa < 3600 ? esphome::str_sprintf(", pompa %u min", (unsigned) (s.pompa / 60)) : TL(", pompa ") + koc_czas_pracy(s.pompa);
    } else if (!s.jest) {
      t += TL("  brak danych");
    } else {
      t += "  " + koc_kg(s.dzien + s.noc);
      if (wyk().krok == 24) t += esphome::str_sprintf(" (noc %.1f)", s.noc);
      unsigned imp = 0, pom = 0;
      if (wyk().krok == 24) imp = k.imp_dnia(g / 24);
      for (int32_t h = g; h < g + wyk().krok && wyk().krok < 24; h++)
        if (k.jest_godzina(h)) {
          imp += k.g->imp[h % KOC_GODZ];
          pom += k.g->pompa[h % KOC_GODZ];
        }
      t += esphome::str_sprintf(", %u zal.", imp);
      if (wyk().krok < 24) t += esphome::str_sprintf(", pompa %u min", pom / 60);
    }
  }
  u_txt(kui.a[0], t);
  float sr = k.srednia();
  if (wyk().temp) {
    float lo[2] = {999, 999}, hi[2] = {-999, -999};
    uint32_t pom = 0;
    for (int i = 0; i < wyk().ile; i++) {
      const Slupek &s = wyk().s[i];
      if (s.jest_w) lo[0] = std::min(lo[0], s.woda), hi[0] = std::max(hi[0], s.woda);
      if (s.jest_p) lo[1] = std::min(lo[1], s.powrot), hi[1] = std::max(hi[1], s.powrot);
      pom += s.pompa;
    }
    static const char *const N[2] = {"woda ", "powrot "};
    for (int i = 0; i < 2; i++)
      u_txt(kui.a[1 + i], TL(N[i]) + (lo[i] > hi[i] ? std::string("--") : esphome::str_sprintf("%.0f-%.0f°", lo[i], hi[i])));
    u_txt(kui.a[3], esphome::str_sprintf("pompa %.1f h", pom / 3600.0f));
  } else {
    u_txt(kui.a[1], TL("dzien ") + koc_kg(dz));
    u_txt(kui.a[2], TL("noc ") + koc_kg(nc));
    u_txt(kui.a[3], std::isnan(sr) ? std::string(TL("sr. --")) : TL("sr. ") + koc_kg(sr) + TL("/dobe"));
  }
  u_kolor(kui.a[3], wyk().temp ? 0x60C060 : 0xC8D0D8);

  // podsumowanie
  std::string c[5] = {TL("\nDzis\nWczoraj\n7 dni\n30 dni\nTen miesiac"), TL("razem"), TL("dzien"), TL("noc"), ""};
  auto wiersz = [&](float razem, float noc) {
    c[1] += "\n" + liczba_kg(razem);
    c[2] += "\n" + liczba_kg(std::max(0.0f, razem - noc));
    c[3] += "\n" + liczba_kg(noc);
  };
  wiersz(k.dzis_kg(), k.dzis_noc());
  wiersz(k.wczoraj_kg(), k.noc_dnia(k.dzis() - 1));
  wiersz(k.suma_dni(7), k.suma_noc(7));
  wiersz(k.suma_dni(30), k.suma_noc(30));
  int m = k.czas_ok ? k.dzien_miesiaca() : 0;
  wiersz(k.suma_dni(m), k.suma_noc(m));
  for (int i = 0; i < 4; i++) u_txt(kui.tab[0][i], c[i]);
  t = TL("Podajnik dzis: ") + koc_czas_pracy(k.dzis_sek()) + esphome::str_sprintf(", %u zal.\n", (unsigned) k.dzis_imp());
  if (wejscia.wejscie[R_POMPA] != WEJ_BRAK)
    t += TL("Pompa dzis: ") + koc_czas_pracy(pompa.s.sek_dzis) + esphome::str_sprintf(", %u zal.\n", (unsigned) pompa.s.zal_dzis);
  t += TL("Od poczatku liczenia: ") + koc_kg(k.s->licz[2].kg) + "\n";
  if (std::isnan(k.zl(1))) {
    t += TL("Koszt: wpisz cene wegla w Ustaw.");
  } else {
    t += esphome::str_sprintf("Koszt: dzis %.2f zl, miesiac %.0f zl", k.zl(k.dzis_kg()), k.zl(k.miesiac_kg()));
    if (!std::isnan(sr)) t += esphome::str_sprintf("\nsrednio %.2f zl na dobe, ok. %.0f zl na miesiac", k.zl(sr), k.zl(sr) * 30);
  }
  if (k.czas_ok && k.jest_dzien(k.s->dzien - 7)) {  // v0.39: tydzień do tygodnia
    const int32_t d = k.s->dzien;
    const std::string x = koszt_tygodnia(k.suma_dni(8) - k.dzis_kg_zapisane(), k.jest_dzien(d - 14) ? k.suma_dni(15) - k.suma_dni(8) : NAN, k.zl(1),
                                         stopniodni(pog_dni, d - 7, 7), stopniodni(pog_dni, d - 14, 7));
    if (!x.empty()) t += "\n" + x;
  }
  t += esphome::str_sprintf("\nDzien %d:00-%d:00, noc %d:00-%d:00", k.ust.dzien_od, k.ust.dzien_do, k.ust.dzien_do, k.ust.dzien_od);
  u_txt(kui.a[4], t);

  // podtrzymanie i praca ciągła
  std::string q[5] = {"", "kg/h", TL("kg/dobe"), TL("czas"), "kg"};
  struct WierszT {
    const char *n;
    int dni, t;
  };
  static const WierszT W[4] = {{"Podtrz. dzis", 1, 1}, {"Praca dzis", 1, 0}, {"Podtrz. 30d", 30, 1}, {"Praca 30d", 30, 0}};
  for (const auto &x : W) {
    uint32_t sek;
    float kg, h = k.tryb_kg_h(x.dni, x.t);
    k.tryb_dni(x.dni, x.t, sek, kg);
    q[0] += std::string("\n") + x.n;
    q[1] += "\n" + (std::isnan(h) ? std::string("--") : esphome::str_sprintf("%.2f", h));
    q[2] += "\n" + (std::isnan(h) ? std::string("--") : esphome::str_sprintf("%.1f", h * 24));
    q[3] += esphome::str_sprintf("\n%u:%02u h", (unsigned) (sek / 3600), (unsigned) (sek / 60 % 60));
    q[4] += "\n" + liczba_kg(kg);
  }
  for (int i = 0; i < 5; i++) u_txt(kui.tab[2][i], q[i]);
  u_txt(kui.a[5], esphome::str_sprintf("Podtrzymanie = ponad %d min miedzy podaniami. kg/dobe = gdyby piec tak pracowal cala dobe.",
                                       k.ust.podtrz_min));

  // ostatnie pełne dni
  c[0] = "";
  c[1] = TL("razem");
  c[2] = TL("dzien");
  c[3] = TL("noc");
  c[4] = TL("zal.");
  for (int i = 1; i <= 14; i++) {
    int32_t d = k.dzis() - i;
    if (!k.jest_dzien(d)) continue;
    c[0] += "\n" + std::string(dzien_tyg(d)) + " " + data_dnia(d);
    wiersz(k.kg_dnia(d), k.noc_dnia(d));
    c[4] += esphome::str_sprintf("\n%u", (unsigned) k.imp_dnia(d));
  }
  if (c[0].empty()) {
    c[0] = TL("jutro rano");
    for (int i = 1; i < 5; i++) c[i].clear();
  }
  for (int i = 0; i < 5; i++) u_txt(kui.tab[1][i], c[i]);
  static const char *const N[3] = {"Licznik A", "Licznik B", "Od poczatku"};
  for (int j = 0; j < 3; j++) {
    const KocLicznik &l = k.s->licz[j];
    u_txt(kui.wart[j], std::string(TL(N[j])) + ":  " + koc_kg(l.kg) + "\n" + koc_czas_pracy(l.sek) +
                        esphome::str_sprintf(", %u zal.\nod ", (unsigned) l.imp) + (l.od ? koc_data(l.od) : std::string(TL("poczatku"))));
  }
  u_txt(kui.wart[3], TL("Pompa CO razem:\n") + koc_czas_pracy(pompa.s.sek_razem) +
                      esphome::str_sprintf("\n%u zalaczen", (unsigned) pompa.s.zal_razem));
}

inline void odswiez_popiol() {
  Kociol &k = koc;
  const float pop = k.popiol_kg();
  u_txt(kui.a[3], koc_kg(pop) + esphome::str_sprintf("  z %.0f kg", k.ust.popiel_poj));
  u_kolor(kui.a[3], pop >= k.ust.popiel_poj ? 0xFF5050 : 0xFFFFFF);
  u_txt(kui.a[4], esphome::str_sprintf("wegiel od oproznienia %.0f kg, popiol %.1f%%", k.s->popiol_wegiel_kg, k.ust.popiol_proc) +
                      (k.s->popiol_od ? TL("\noprozniony ") + koc_data(k.s->popiol_od) : std::string("")));
  if (kui.pop_wpis) u_txt(kui.a[5], esphome::str_sprintf("%.1f kg", kui.pop_wpis->state));
}

inline void odswiez_porcje() {
  Kociol &k = koc;
  const bool imp = k.ust.metoda == 1;
  u_txt(kui.a[0], imp ? esphome::str_sprintf("%.1f g", k.ust.g_imp) : esphome::str_sprintf("%.1f g/s", k.ust.g_s));
  std::string t;
  if (k.d->cal_kg <= 0) {
    t = k.d->cal_od ? TL("Zasobnik byl pusty - czekam na zasyp") : TL("Pomiar zacznie sie, gdy zaznaczysz pusty zasobnik");
  } else {
    t = esphome::str_sprintf("Zasypano %.0f kg", k.d->cal_kg) + (k.d->cal_od > 1 ? TL(", od ") + koc_data(k.d->cal_od) : std::string("")) +
        esphome::str_sprintf("\npodan: %u", (unsigned) k.d->cal_imp);
    float zw = k.zasyp_wynik();
    if (!std::isnan(zw)) t += esphome::str_sprintf("\ngdyby skonczyl sie teraz: %.1f %s", zw, k.ust.metoda == 1 ? TL("g na podanie") : "g/s");
  }
  u_txt(kui.a[1], t);

  float w = k.kal_wynik();
  t = k.kalibracja ? (k.aktywny ? TL("POMIAR - podajnik pracuje") : TL("POMIAR - czekam na podajnik"))
                               : (k.kal_ms || k.kal_imp ? TL("Pomiar zatrzymany") : TL("Gotowe do pomiaru"));
  t += esphome::str_sprintf("\npraca %.1f s, %u zal.", k.kal_ms_teraz() / 1000.0f, (unsigned) k.kal_imp);
  if (!std::isnan(w)) t += imp ? esphome::str_sprintf("  ->  %.1f g/zal.", w) : esphome::str_sprintf("  ->  %.2f g/s", w);
  u_txt(kui.a[4], t);
  if (kui.a[5]) {
    u_txt(lv_obj_get_child(kui.a[5], 0), k.kalibracja ? "Stop" : "Start");
    lv_obj_set_style_bg_color(kui.a[5], barwa(k.kalibracja ? 0xB23A3A : 0x1E88E5), 0);
  }
  u_txt(kui.a[6], esphome::str_sprintf("%.0f g", k.kal_gram));
  u_txt(kui.a[7], !k.kal_zapis ? "" : k.kal_zapis == 1 ? TL("Zapisane.") : TL("Nie zapisano: brak pomiaru. Najpierw Start, uruchom podajnik, potem Stop."));
}


inline std::string opis_pogody;  // własne temperatury, gdy ekranem głównym jest Pogoda (co 5 s z kociol.yaml)
// opis tego modułu na listę i dla innych modułów
inline std::string opis_wlasny(bool &alarm) {
  alarm = false;
  if (sync_modul.rola == M_AKWARIUM) {
    alarm = akw.alarm();
    return akw.skrot();
  }
  if (sync_modul.rola == M_REKUPERACJA) {
    alarm = rek.alarm();
    return rek.skrot();
  }
  if (sync_modul.rola != M_KOCIOL) return opis_pogody.empty() ? TL("brak czujnikow") : opis_pogody;
  const Kociol &k = koc;
  alarm = k.zgasl || k.nie_rusza || k.malo_wegla();
  if (k.zgasl) return TL("PIEC CHYBA ZGASL, woda ") + stopnie(k.woda);
  if (k.nie_rusza) return TL("Podajnik nie rusza, woda ") + stopnie(k.woda);
  if (k.malo_wegla()) return TL("Malo wegla: ") + koc_kg(k.s->zasobnik_kg);
  static const char *const T[4] = {"", "pali, ", "podtrzymuje, ", "stoi, "};
  return std::string(TL(T[k.tryb()])) + TL("woda ") + stopnie(k.woda) + TL(", wegiel ") + koc_kg(k.s->zasobnik_kg);
}


inline void odswiez_akw() {
  if (!kui.wykres) return;
  if (sync_modul.rola == rola_widoku() && koc.czas_ok)
    historia_do_wykresu(kui.co == V_REKUPERACJA ? rek.czujnik(kui.akw_cz) : pogoda::DS_PIERWSZY + kui.akw_cz, kui.akw_cz, koc.teraz, akw.h);
  auto robocza = wyk_roboczy();
  if (!robocza) return;
  Wykres &n = *robocza;
  licz_wykres_akw(n);
  if (wyk_nowy(robocza)) lv_obj_invalidate(kui.wykres);
  for (int i = 0; i < 3; i++) {
    lv_color_t c = barwa(i == wyk_okres ? 0x1E88E5 : 0x37474F);
    if (!lv_color_eq(lv_obj_get_style_bg_color(kui.okres[i], LV_PART_MAIN), c)) lv_obj_set_style_bg_color(kui.okres[i], c, 0);
  }
  const Punkt c = punkt(kui.akw_cz);
  const bool cis = wyk_cisnienie();
  auto st = [cis](float v) {
    if (!cis || std::isnan(v)) return stopnie(v);
    #ifdef Z_REK_OT
    if (kui.akw_cz >= REK_OT0) return esphome::str_sprintf(kui.akw_cz == REK_OSTATNI ? "%.0f m3/h" : "%.0f Pa", v);
    #endif
    return esphome::str_sprintf("%.0f hPa", v);
  };
  std::string t = std::string(TL(c.nazwa)) + "  " + st(c.t);
  if (wyk().wybrany >= 0) {
    int32_t g = wyk().od + wyk().wybrany * wyk().krok;
    const Slupek &s = wyk().s[wyk().wybrany];
    t = std::string(dzien_tyg(g / 24)) + esphome::str_sprintf(" %d:00-%d:00  ", (int) (g % 24), (int) (g % 24 + wyk().krok)) +
        (s.jest_w ? TL("srednio ") + st(s.woda) : std::string(TL("brak danych")));
  } else if (!sync_modul.swieze(rola_widoku())) {
    t = TL("Czekam na dane z modulu...");
  } else if (cis && akw.h.czujnik != kui.akw_cz) {  // starszy rekuperator nie zapisuje ciśnienia
    t += TL("  (czekam na historie)");
  }
  u_txt(kui.a[0], t);
  float lo = 9999, hi = -999, suma = 0;
  int ile = 0;
  for (int i = 0; i < wyk().ile; i++)
    if (wyk().s[i].jest_w) {
      lo = std::min(lo, wyk().s[i].woda);
      hi = std::max(hi, wyk().s[i].woda);
      suma += wyk().s[i].woda;
      ile++;
    }
  u_txt(kui.a[1], ile ? "max " + st(hi) : std::string("max --"));
  u_txt(kui.a[2], ile ? "min " + st(lo) : std::string("min --"));
  u_txt(kui.a[3], ile ? TL("srednio ") + st(suma / ile) : std::string(TL("srednio --")));
  u_txt(kui.a[4], std::string(TL(c.nazwa)) + "   " LV_SYMBOL_RIGHT + TL(" nastepny czujnik"));
}

inline void u_przycisk_kolor(lv_obj_t *b, uint32_t kolor) {
  if (b && !lv_color_eq(lv_obj_get_style_bg_color(b, LV_PART_MAIN), barwa(kolor))) lv_obj_set_style_bg_color(b, barwa(kolor), 0);
}
// "do 20:00 potem OFF" albo pusty, gdy harmonogram nie działa
inline std::string harm_opis() {
  const RekUst &u = rek.d.u;
  if (!u.harm_wl || !koc.czas_ok) return "";
  struct tm a;
  localtime_r(&koc.teraz, &a);
  int od, n, nt;
  if (harm_teraz(u, a.tm_hour * 60 + a.tm_min, od, n, nt) < 0) return "";
  return "o " + hhmm(n) + " " + TL(tryb_txt(nt));
}
inline void odswiez_harm() {
  const RekUst &u = rek.d.u;
  u_txt(kui.a[0], u.harm_wl ? TL("Harmonogram: WLACZONY") : TL("Harmonogram: wylaczony"));
  if (kui.a[0]) u_przycisk_kolor(lv_obj_get_parent(kui.a[0]), u.harm_wl ? 0x1E88E5 : 0x37474F);
  std::string h = harm_opis();
  u_txt(kui.a[1], std::string(TL("Teraz ")) + TL(tryb_txt(rek.d.u.tryb)) + (h.empty() ? "" : ",  " + h));
  for (int i = 0; i < HARM_N; i++) {
    if (!kui.zal[i]) return;
    int t = u.harm_tryb[i];
    u_txt(kui.zal[i], hhmm(u.harm_godz[i]));
    u_kolor(kui.zal[i], t < 0 ? 0x56606B : 0xFFFFFF);
    u_txt(kui.wart[i], tryb_txt(t));
    u_przycisk_kolor(lv_obj_get_parent(kui.wart[i]), t < 0 ? 0x2C3846 : t == TRYB_OFF ? 0xB23A3A : t ? 0x37474F : 0x1E88E5);
  }
}



}  // namespace kolaj
