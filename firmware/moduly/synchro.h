// =====================================================================
//  EspTool 2,8" - rozmowa modułów przez domową sieć Wi-Fi
//
//  Rola modułu (Ustawienia -> POLACZENIE MODULOW):
//    Kociol   - ma podłączone wejścia i czujniki pieca, liczy węgiel,
//    Akwarium - temperatury wody i ostrzeżenia (akwarium.h),
//    Rekuperacja - biegi na przekaźnikach, harmonogram (rekuperacja.h),
//    Odbior   - sam nic nie mierzy dla innych, pokazuje pozostałe moduły.
//  Każdy moduł co 5 s ogłasza swoją nazwę, rolę i krótki opis stanu (lista "Moduly"),
//  każdy może otworzyć ekrany pozostałych.
//
//  "Podgląd" niżej = moduł, który pokazuje piec, a sam nim nie jest.
//
//  Podgląd woła w sieci (broadcast UDP), piec odpowiada tylko temu, kto wołał:
//  co sekundę stan bieżący, a liczniki i historię po każdej zmianie i co minutę.
//  Struktury idą wprost z pamięci, więc oba moduły muszą mieć program z tym samym
//  numerem SYNC_WERSJA i takimi samymi rozmiarami struktur.
//
//  Polecenia z podglądu (zasyp, popiół) są podpisane wspólnym kluczem z secrets.yaml
//  (klucz_synchro, HMAC-SHA256) i jednorazowym numerem od pieca, więc obce urządzenie
//  w sieci nic nie zmieni, a powtórzony pakiet nie doda węgla drugi raz.
// =====================================================================
#pragma once
#include <cstring>
#include <functional>
#include <string>
#include "lista_miejsc.h"
#include "jezyk.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "akwarium.h"
#if defined(PLYTKA35R) || defined(Z_LICZNIK)
#include "miernik.h"
#endif
#include "kociol.h"
#include "rekuperacja.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "esp_random.h"
#include "mbedtls/md.h"
#include "dzwieki.h"
#include "ostrzezenia.h"
#include "wiadomosci.h"
#include "wejscia.h"
#include "straznik.h"
#include "wyniki.h"
#include "osoby.h"
#include "mbedtls/aes.h"

namespace kolaj {

static const char *const TAG_S = "synchro";
static const uint16_t SYNC_PORT = 45028;
static const uint32_t SYNC_MAGIC = 0x4B4F4332;  // "KOC2"
static const uint8_t SYNC_WERSJA = 3;       // v0.11+; piec rozmawia też z podglądami v0.10 (wersja 2)
static const uint8_t SYNC_NAJSTARSZA = 2;
static const int16_t SYNC_BRAK = INT16_MIN;

enum SyncTyp : uint8_t { S_SZUKAM, S_BIEZACE, S_STAN, S_GODZINY, S_DODATKI, S_USTAWIENIA, S_TEMP, S_TYPOW, S_POLECENIE = 20, S_OBECNY, S_CHCE, S_AKW, S_HIST, S_REK, S_NAZWA, S_CHCE_CZ, S_CZUJNIKI, S_EKRAN, S_ROZUMIEM, S_REKX, S_WIADOMOSC, S_WYNIK, S_CHCE_WYN, S_OSOBY, S_OSOBA, S_WYNIK2, S_NOWOSC, S_REKOT, S_ETAP, S_KONIEC };
static_assert(S_REKOT == 39, "S_REKOT - taki sam w czujniki/rek_protokol.h");  // S_KONIEC zawsze ostatni: dalsze typy odbiór pomija
enum RolaModulu : uint8_t { M_KOCIOL, M_ODBIOR, M_AKWARIUM, M_REKUPERACJA, M_ROL };  // kolejność jak w liście wyboru
enum Polecenie : uint8_t { P_ZASYP = 1, P_USTAW_STAN, P_PUSTY, P_POPIOL, P_POPIOL_PUSTY, P_USUN_ZASYP };
// P_ZASYP, pole ts: co z tym, co pokazywał licznik (v0.72; starszy moduł kotła zawsze dodaje do reszty)
enum Zasyp : uint32_t { Z_RESZTA = 0, Z_PUSTY, Z_PUSTY_PORCJA, Z_MINUS };
enum WynikPolecenia { W_WYSYLAM, W_ZROBIONE, W_ODRZUCONE, W_BRAK_ODPOWIEDZI, W_ZAJETY, W_BRAK_PIECA, W_BRAK_KLUCZA };

struct SyncNaglowek {
  uint32_t magic;
  uint8_t wersja, typ;
  uint16_t dlugosc;  // samych danych
  char nazwa[24];
};
struct SyncBiezace {
  float woda, powrot, spaliny, piwnica, dht, wilg;
  float kal_gram;
  uint32_t kal_ms, kal_imp;
  uint16_t maska;
  uint8_t adres, aktywny, pompa, kalibracja, zgasl, nie_rusza;
  uint8_t wejscie[ROL], praca[ROL], odwroc[ROL];
  char program[12];
  uint32_t sol[2];       // jednorazowy numer do podpisania następnego polecenia
  uint32_t ost_polecenie;  // numer ostatnio przyjętego polecenia
  uint32_t ost_wynik;      // 1 = wykonane, 0 = odrzucone
};
struct SyncPolecenie {
  uint32_t id, sol[2];
  uint32_t co;
  float wartosc;
  uint32_t ts;           // dla P_USUN_ZASYP: który zasyp, dla P_ZASYP: Zasyp
  uint8_t podpis[32];    // HMAC-SHA256 z pól powyżej
};
struct SyncUstawienia {
  PompaStan pompa;
  KocUst ust;
};
struct SyncTemp {
  int16_t t[2][KOC_GODZ];  // średnia woda / powrót w godzinie, x10 (miejsca jak w KocGodziny)
};

struct SyncObecny {
  uint8_t rola, alarm;
  char opis[42];
};
// v0.19+: nazwa i opis nadane przez użytkownika oraz prognoza pieca (starsze wersje pomijają ten pakiet)
struct SyncNazwa {
  char nazwa[20], opis[32];
  int16_t prognoza;  // minuty do zmiany trybu pieca, -1 = brak
  uint8_t rez[10];
};
// v0.20+: czujniki modułu na życzenie (S_CHCE_CZ), żeby inny moduł mógł je pokazać jak własne
struct SyncCzujnik {
  char n[12];
  int16_t t, h, tmin, tmax;  // x10, SYNC_BRAK = nie ma
};
struct SyncCzujniki {
  SyncCzujnik c[pogoda::CZUJNIKI];
  int8_t glowny;      // -1 = brak czujników
  uint8_t rez[3];
  int32_t ost;        // numer bieżącej godziny (czas lokalny)
  int16_t hist[24];   // główny czujnik, średnie godzinowe x10, ostatnia = bieżąca godzina
};
// v0.20+: co moduł pokazuje na swoim ekranie i ile ma czujników
struct SyncEkran {
  uint8_t czujnikow, rez[3];
  char co[20];
};
// moduł znaleziony w sieci
struct Modul {
  sockaddr_in adres;
  uint32_t ost;  // millis() ostatniego ogłoszenia, 0 = wolne miejsce
  uint8_t rola, alarm;
  char nazwa[24];
  char opis[42];
  char ekran[20];            // co pokazuje (v0.20+), puste = nie wiadomo
  uint8_t czujnikow;         // v0.20+: można go wybrać do odczytu, nawet bez funkcji
  char wysw[20], opis2[32];  // nazwa i opis użytkownika, puste w starszych wersjach
  int16_t prognoza;
  Obecnosc straz;            // v0.32: strażnik modułów
};

class Synchro {
 public:
#ifdef BEZ_KOTLA
  static constexpr bool podglad = true;  // v0.49: kompilator sam wyrzuca wtedy cały kod sterownika kotła
#else
  bool podglad = false;
#endif
  uint8_t rola = M_KOCIOL;
  bool chce_kociol = true;    // podgląd: czy teraz potrzebne są dane pieca
  uint8_t chce_rola = M_ROL;  // ekrany którego modułu są otwarte: M_AKWARIUM albo M_REKUPERACJA (M_ROL = żaden)
  int wykres_czujnik = -1;    // wykres którego czujnika (-1 = niepotrzebny)
  static const int MODULOW = 20;
  ListaMiejsc<Modul, MODULOW> moduly;  // v0.95: pamięć dopiero na znaleziony moduł (ok. 200 B), dawniej 3,6 kB na stałe
  std::function<void(SyncNazwa &)> przedstaw;   // YAML: nazwa i opis tego modułu
  // v0.66: "na stronie jest wersja X" od innego modułu. Bez podpisu, bo nic nie zmienia: słuchacz sam sprawdza stronę (nowosci.h)
  void (*nowosc)(const char *wersja) = nullptr;
  void nowosc_wyslij(const char *wersja) {
    char t[12] = "";
    strncpy(t, wersja, sizeof(t) - 1);
    if (gniazdo_ >= 0) wyslij_(S_NOWOSC, t, sizeof(t), wszyscy_());
  }
  #if defined(PLYTKA35R) || defined(Z_LICZNIK)
  // v0.86: test poboru z miernikiem w innym module: badany mówi, w którym jest etapie (miernik.h). Bez podpisu, to tylko opis.
  void (*etap_poboru)(const SyncEtap &, const char *kto) = nullptr;
  void etap_wyslij(const SyncEtap &x) {
    if (gniazdo_ >= 0) wyslij_(S_ETAP, &x, sizeof(x), wszyscy_());
  }
  #endif
  std::function<void(SyncObecny &)> opisz;      // YAML: rola, alarm i opis tego modułu
  std::function<void(const Modul &, bool)> alarm;  // zmiana ostrzeżenia w innym module
  // v0.25: ktoś potwierdził ostrzeżenie modułu o tej nazwie; v0.30: w ostatnim bajcie jego rodzaj (0 = starsza wersja)
  std::function<void(const char *, uint8_t)> rozumiem;
  void rozumiem_wyslij(const char *kto, uint8_t rodzaj) {
    if (gniazdo_ < 0) return;
    char k[24] = {};
    strncpy(k, kto, sizeof(k) - 1);
    k[sizeof(k) - 1] = (char) rodzaj;
    wyslij_(S_ROZUMIEM, k, sizeof(k), wszyscy_());
  }

  // v0.31: wiadomości na ekranach (wiadomosci.h); starsze wersje pomijają ten pakiet
  std::function<void(const SyncWiadomosc &, const char *)> wiadomosc;
  void wiadomosc_wyslij(const SyncWiadomosc &w) {
    if (gniazdo_ >= 0) wyslij_(S_WIADOMOSC, &w, sizeof(w), wszyscy_());
  }
  bool obecny(const Modul &m) const { return m.ost && esphome::millis() - m.ost < 20000; }
  // v0.32: co sekundę; siec = Wi-Fi tego modułu działa
  void pilnuj(bool siec, time_t teraz, const std::function<void(const Modul &, bool)> &zmiana) {
    for (auto &m : moduly) {
      if (!m.ost) continue;
      const bool bylo = m.straz.milczy();
      m.straz.tick(obecny(m), siec, teraz);
      if (bylo != m.straz.milczy() && (obecny(m) || !bylo)) zmiana(m, !bylo);
    }
  }
  bool na_liscie(const Modul &m) const { return obecny(m) || (m.ost && m.straz.znany()); }
  bool zamilkl(const Modul &m) const { return m.ost && m.rola != M_ODBIOR && m.rola < M_ROL && !obecny(m) && m.straz.milczy(); }
  // inny moduł w tej samej roli (poza Odbiorem to pomyłka)
  const Modul *sobowtor() const { return rola == M_ODBIOR ? nullptr : znajdz(rola); }
  // moduł wybrany do odczytu (nazwa sieciowa), pusta = pierwszy o danej roli
  char wybrany[24] = "";
  bool chce_czujniki = false;  // ekran pokazuje czujniki wybranego modułu
  SyncCzujniki obce{};
  uint32_t ost_obce = 0;
  std::function<void(SyncCzujniki &)> moje_czujniki;  // YAML
  std::function<void(SyncEkran &)> moj_ekran;         // YAML
  const Modul *wybrany_modul() const {
    for (const auto &m : moduly)
      if (wybrany[0] && obecny(m) && strcmp(m.nazwa, wybrany) == 0) return &m;
    return nullptr;
  }
  void zapomnij_dane() {  // po zmianie wybranego modułu
    ost_dane_ = ost_obce = 0;
    rek_dod_puste(rek.dod);
#ifdef Z_REK_OT
    rek.ot_kiedy = 0;
#endif
  }
  std::function<void()> po_rek;  // podgląd: po odebraniu danych rekuperacji (np. ustawienia w trakcie wysyłania)
  // obecny moduł o danej roli: najpierw wybrany, potem pierwszy z listy
  const Modul *znajdz(uint8_t r) const {
    if (const Modul *m = wybrany_modul())
      if (m->rola == r) return m;
    for (const auto &m : moduly)
      if (obecny(m) && m.rola == r) return &m;
    return nullptr;
  }
  // czy dane akwarium / rekuperacji są świeże (własny moduł zawsze)
  bool swieze(uint8_t r) const { return rola == r || (ost_dane_ && dane_rola_ == r && esphome::millis() - ost_dane_ < 10000); }
  SyncBiezace b{};       // piec: do wysłania, podgląd: odebrane
  SyncTemp *temp = nullptr;  // tylko podgląd
  std::string nazwa;     // nazwa tego modułu
  std::string program;
  std::string klucz;
  void wklejony_klucz(const std::string &x) {  // v0.82: ze strony modułu; spacja albo enter z kopiowania psuły podpis
    klucz.clear();
    for (char c : x)
      if ((uint8_t) c > 32 && c != 127) klucz += c;
  }
  // piec: wykonanie polecenia (YAML), podgląd: co pokazać użytkownikowi
  std::function<bool(const char *kto, int co, float wartosc, uint32_t ts)> wykonaj;
  std::function<void(WynikPolecenia)> wynik;

  // podgląd: wysłanie polecenia do pieca (powtarzane co sekundę do potwierdzenia, najwyżej 8 s)
  void polec(int co, float wartosc, uint32_t ts = 0) {
    const bool do_rek = co >= P_REK_TRYB;
    if (do_rek ? !swieze(M_REKUPERACJA) || !znajdz(M_REKUPERACJA) : !polaczony() || !komplet()) return zglos_(W_BRAK_PIECA);
    #ifdef Z_REK_OT
    if (klucz.size() < 32) return zglos_(W_BRAK_KLUCZA);  // bez podpisu nie ma czego wysyłać
    #endif
    if (pol_.id) return zglos_(W_ZAJETY);
    memset(&pol_, 0, sizeof(pol_));
    do pol_.id = esp_random(); while (!pol_.id);
    pol_.co = co;
    pol_.wartosc = wartosc;
    pol_.ts = ts;
    pol_od_ = esphome::millis();
    zglos_(W_WYSYLAM);
    wyslij_polecenie_();
  }

  void start(uint8_t r) {
    rola = r;
#ifndef BEZ_KOTLA
    podglad = r != M_KOCIOL;
#endif
    b.woda = b.powrot = b.spaliny = b.piwnica = b.dht = b.wilg = NAN;
    if (podglad) {
      koc.tylko_podglad = true;
      if (!pogoda::oszcz.ma(pogoda::O_KOCIOL)) pamiec_podgladu_();
    }
    nowa_sol_();
    gotowe_ = true;
  }

  bool wysyla() const { return pol_.id != 0; }
  bool polaczony() const { return ost_odbior_ && esphome::millis() - ost_odbior_ < 15000; }
  bool byl_polaczony() const { return ost_odbior_ != 0; }
  // dane z kompletu: bieżące + liczniki (żeby nie pokazywać zer)
  bool komplet() const { return (mam_ & KOMPLET) == KOMPLET; }

  // lista modułów od nowa; ogłoszenia przychodzą co 5 s
  void szukaj_modulow() {
    for (auto &m : moduly) m = {};
    ost_obecny_ = 0;
  }
  void szukaj_ponownie() {
    piec_ = {};
    ost_odbior_ = 0;
    ost_wolanie_ = 0;
    zla_wersja_ = false;
  }

  std::string opis() const {
    if (!podglad) {
      std::string t = TL("Kociol, podgladow: ") + std::to_string(ile_podgladow());
      for (const auto &p : podglady_)
        if (p.ost) t += "\n" + std::string(p.nazwa) + " (" + ip_(p.adres) + ")";
      return t;
    }
    if (!chce_kociol) {
      int n = 0;
      for (const auto &m : moduly) n += obecny(m);
      return TL("Innych modulow w sieci: ") + std::to_string(n);
    }
    if (zla_wersja_) return TL("Piec ma inna wersje programu - wgraj te sama");
    if (polaczony()) return TL("Polaczono: ") + std::string(nazwa_pieca_) + " " + std::string(b.program) + "\n" + ip_(piec_);
    if (!ost_odbior_) return TL("Szukam modulu pieca w sieci...");
    return TL("Brak polaczenia od ") + koc_czas_pracy((esphome::millis() - ost_odbior_) / 1000);
  }
  int ile_podgladow() const {
    int n = 0;
    for (const auto &p : podglady_) n += p.ost != 0;
    return n;
  }

  // co 200 ms
  void petla() {
    if (!gotowe_) return;
    uint32_t ms = esphome::millis();
    if (gniazdo_ < 0 && !otworz_(ms)) return;
    odbierz_(ms);
    wyniki_gier_(ms);
    domownicy_(ms);
    if (ms - ost_obecny_ >= 5000) {
      ost_obecny_ = ms;
      SyncObecny o{};
      if (opisz) opisz(o);
      o.rola = rola;
      wyslij_(S_OBECNY, &o, sizeof(o), wszyscy_());
      if (przedstaw && ++nr_obecny_ % 2) {
        SyncNazwa x{};
        x.prognoza = -1;
        przedstaw(x);
        wyslij_(S_NAZWA, &x, sizeof(x), wszyscy_());
        SyncEkran e{};
        if (moj_ekran) moj_ekran(e);
        wyslij_(S_EKRAN, &e, sizeof(e), wszyscy_());
      }
    }
    if (pol_.id && ms - pol_od_ > 8000) {
      pol_.id = 0;
      zglos_(W_BRAK_ODPOWIEDZI);
    } else if (pol_.id && ms - pol_ost_ >= 1000) {
      wyslij_polecenie_();
    }
    if (chce_rola != M_ROL && rola != chce_rola && (ms - ost_chce_ >= 2000 || wykres_czujnik != ost_czujnik_)) {
      ost_chce_ = ms;
      ost_czujnik_ = wykres_czujnik;
      int8_t cz = wykres_czujnik;
      if (const Modul *m = znajdz(chce_rola)) wyslij_(S_CHCE, &cz, 1, m->adres);
    }
    if (chce_czujniki && ms - ost_chce_cz_ >= 3000) {
      ost_chce_cz_ = ms;
      uint8_t x = 0;
      if (const Modul *m = wybrany_modul()) wyslij_(S_CHCE_CZ, &x, 1, m->adres);
    }
    if (podglad && chce_kociol) podglad_ms_ = ms;
    // v0.42: dane kotła, których od 5 minut nikt nie ogląda, oddają pamięć; kocioł przyśle je od nowa
    if (podglad && koc.sa_dane() && ms - podglad_ms_ > 300000 && pogoda::oszcz.ma(pogoda::O_KOCIOL)) {
      koc.zwolnij();
      free(temp);
      temp = nullptr;
      mam_ = 0;
      ESP_LOGI(TAG_S, "Dane kotla zwolnione z pamieci");
    }
    if (podglad && !chce_kociol && !(pol_.id && pol_.co < P_REK_TRYB)) return;
    if (podglad) {
      // gdy piec odpowiada: przypomnienie co 5 s wprost do niego, inaczej wołanie do wszystkich co 3 s
      bool jest = polaczony();
      if (ost_wolanie_ == 0 || ms - ost_wolanie_ >= (jest ? 5000u : 3000u)) {
        ost_wolanie_ = ms ? ms : 1;
        sockaddr_in a = jest ? piec_ : wszyscy_();
        uint8_t co = mam_;  // czego brakuje, piec dośle
        wyslij_(S_SZUKAM, &co, 1, a);
      }
      return;
    }
    for (auto &p : podglady_)
      if (p.ost && ms - p.ost > 30000) {
        ESP_LOGI(TAG_S, "Podglad %s przestal odpowiadac", p.nazwa);
        p = {};
      }
    if (ile_podgladow() == 0) return;
    if (ms - ost_biezace_ >= 1000) {
      ost_biezace_ = ms;
      biezace_();
      for (auto &p : podglady_)
        if (p.ost) wyslij_(S_BIEZACE, &b, sizeof(b), p.adres, p.wersja);
      if (++sekundy_ % 2 == 0) zmiany_(sekundy_ % 60 == 0);
      return;
    }
    // najwyżej jedna duża porcja na obieg, po kolei dla każdego podglądu i każdego rodzaju danych
    // (gdy piec pracuje, zmiany przychodzą szybciej, niż da się je wysłać - ostatni podgląd nie dostawał nic)
    static const int RODZ = S_TYPOW - S_STAN;
    for (int i = 0; i < WIDZOW; i++) {
      Widz &p = podglady_[nast_widz_];
      nast_widz_ = (nast_widz_ + 1) % WIDZOW;
      for (int j = 0; j < RODZ && p.ost; j++) {
        const int t = S_STAN + (p.nast + j) % RODZ;
        if (!(p.wyslac & (1 << t))) continue;
        p.nast = (t - S_STAN + 1) % RODZ;
        p.wyslac &= ~(1 << t);
        porcja_((SyncTyp) t, p.adres, p.wersja);
        return;
      }
    }
  }

  // średnia temperatura z godzin [p, p + ile) czasu lokalnego; co: 0 woda, 1 powrót
  bool temperatura(int co, int32_t p, int ile, float &v) const {
    if (!temp) return false;
    float x = 0;
    int n = 0;
    for (int32_t g = p; g < p + ile; g++) {
      if (g <= koc.g->ost - KOC_GODZ || g > koc.g->ost || g < 0) continue;
      int16_t t = temp->t[co][g % KOC_GODZ];
      if (t == SYNC_BRAK) continue;
      x += t / 10.0f;
      n++;
    }
    if (n) v = x / n;
    return n > 0;
  }

  // Aktualizacja przez Wi-Fi zatrzymuje pętlę programu. Nieczytane pakiety innych modułów trzymałyby bufory Wi-Fi
  // (do 6) i przesyłanie by stanęło. Po nieudanej aktualizacji gniazdo otwiera się samo.
  void wstrzymaj() {
    if (gniazdo_ >= 0) ::close(gniazdo_);
    gniazdo_ = -1;
  }

 private:
  static const uint8_t KOMPLET = (1 << S_BIEZACE) | (1 << S_STAN) | (1 << S_GODZINY) | (1 << S_DODATKI) | (1 << S_USTAWIENIA);
  static const int BUF = 1200;
  struct Widz {
    sockaddr_in adres;
    uint32_t ost;
    uint8_t wersja;
    uint8_t wyslac;
    uint8_t nast;  // od którego rodzaju danych zacząć następnym razem
    char nazwa[24];
  };

  static sockaddr_in wszyscy_() {
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(SYNC_PORT);
    a.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    return a;
  }
  void ekran_(const SyncNaglowek &n, int ile) {
    SyncEkran x;
    if (ile != (int) sizeof(x)) return;
    memcpy(&x, buf_ + sizeof(SyncNaglowek), sizeof(x));
    for (auto &m : moduly)
      if (m.ost && strcmp(m.nazwa, n.nazwa) == 0) {
        memcpy(m.ekran, x.co, sizeof(m.ekran));
        m.ekran[sizeof(m.ekran) - 1] = 0;
        m.czujnikow = x.czujnikow;
      }
  }
  void nazwa_(const SyncNaglowek &n, int ile) {
    SyncNazwa x;
    if (ile != (int) sizeof(x)) return;
    memcpy(&x, buf_ + sizeof(SyncNaglowek), sizeof(x));
    for (auto &m : moduly)
      if (m.ost && strcmp(m.nazwa, n.nazwa) == 0) {
        memcpy(m.wysw, x.nazwa, sizeof(m.wysw));
        memcpy(m.opis2, x.opis, sizeof(m.opis2));
        m.wysw[sizeof(m.wysw) - 1] = m.opis2[sizeof(m.opis2) - 1] = 0;
        m.prognoza = x.prognoza;
      }
  }
  void obecny_(const SyncNaglowek &n, const sockaddr_in &a, uint32_t ms) {
    SyncObecny o;
    memcpy(&o, buf_ + sizeof(SyncNaglowek), sizeof(o));
    o.opis[sizeof(o.opis) - 1] = 0;
    if (o.rola >= M_ROL || nazwa == n.nazwa) return;  // własne ogłoszenie
    Modul *m = nullptr, *wolny = nullptr;
    for (auto &x : moduly) {
      if (x.ost && strcmp(x.nazwa, n.nazwa) == 0) m = &x;
      if (!wolny || !x.ost || (wolny->ost && ms - x.ost > ms - wolny->ost)) wolny = wolny && !wolny->ost ? wolny : &x;
    }
    if (!m) {  // nowy: wolne miejsce albo najdawniej widziany
      if (!wolny || wolny->ost)
        if (Modul *x = moduly.dodaj()) wolny = x;
      if (!wolny || (wolny->ost && obecny(*wolny))) return;
      m = wolny;
      *m = {};
      m->prognoza = -1;
      strncpy(m->nazwa, n.nazwa, sizeof(m->nazwa) - 1);
      ESP_LOGI(TAG_S, "Modul w sieci: %s (%s)", m->nazwa, ip_(a).c_str());
    }
    m->adres = a;
    m->ost = ms ? ms : 1;
    m->rola = o.rola;
    memcpy(m->opis, o.opis, sizeof(m->opis));
    bool bylo = m->alarm;
    m->alarm = o.alarm;
    if (alarm && bylo != (o.alarm != 0)) alarm(*m, o.alarm);
  }
  // dane akwarium i rekuperacji: pytanie (co 2 s z otwartego ekranu) i odpowiedź
  void wyslij_rek_(const sockaddr_in &a) {
    rek.d.sol[0] = sol_[0];
    rek.d.sol[1] = sol_[1];
    rek.d.ost_polecenie = ost_pol_;
    rek.d.ost_wynik = ost_wynik_;
    wyslij_(S_REK, &rek.d, sizeof(rek.d), a);
    RekDod x;  // ten moduł: bez BMP, źródła jak w ZRODLO_TXT (zrodel = 0)
    rek_dod_puste(x);
    wyslij_(S_REKX, &x, sizeof(x), a);
  }
  void pytanie_(int ile, const sockaddr_in &a) {
    if (ile != 1 || (rola != M_AKWARIUM && rola != M_REKUPERACJA)) return;
    const int cz = (int8_t) buf_[sizeof(SyncNaglowek)];
    if (rola == M_AKWARIUM) wyslij_(S_AKW, &akw.d, sizeof(akw.d), a);
    else wyslij_rek_(a);
    if (cz < 0 || cz > 3 || !koc.czas_ok) return;
    AkwHist &x = *(AkwHist *) (buf_ + sizeof(SyncNaglowek));
    historia_do_wykresu(rola == M_AKWARIUM ? pogoda::DS_PIERWSZY + cz : rek.czujnik(cz), cz, koc.teraz, x);
    wyslij_(S_HIST, &x, sizeof(x), a);
  }
  void odpowiedz_(const SyncNaglowek &h, int ile, uint32_t ms) {
    if (rola == chce_rola) return;
    if (h.typ == S_AKW && chce_rola == M_AKWARIUM) {
      if (!wez_(akw.d, ile)) return;
      for (auto &c : akw.d.c) c.nazwa[sizeof(c.nazwa) - 1] = 0;
    } else if (h.typ == S_REK && chce_rola == M_REKUPERACJA) {
      if (!wez_(rek.d, ile)) return;
      rek.d.u.tryb = std::min<uint8_t>(rek.d.u.tryb, TRYB_OFF);
      #ifdef Z_REK_OT
      if (rek.d.u.tryb == 3 && rek.d.u.ost_bieg > TRYB_OFF && rek.d.u.ost_bieg <= TRYB_MAX) rek.d.u.tryb = rek.d.u.ost_bieg;  // biegi 4 i 5
      #endif
      for (auto &x : rek.d.u.harm_tryb) x = std::max<int>(-1, std::min<int>(x, TRYB_MAX));
      potwierdzenie_(true, rek.d.ost_polecenie, rek.d.ost_wynik);
      if (!ost_dane_ || dane_rola_ != M_REKUPERACJA) ESP_LOGI(TAG_S, "Rekuperator: dane z %s, tryb %u", h.nazwa, rek.d.u.tryb);
      if (po_rek) po_rek();
    } else if (h.typ == S_REKX && chce_rola == M_REKUPERACJA) {
      if (!wez_(rek.dod, ile)) return;
      if (std::isnan(bmp_log_) != std::isnan(rek.dod.bmp_p)) ESP_LOGI(TAG_S, "Rekuperator: BMP %.1f hPa, zrodel %u", rek.dod.bmp_p, rek.dod.zrodel);
      bmp_log_ = rek.dod.bmp_p;
      rek.dod.zrodel = std::min<uint8_t>(rek.dod.zrodel, REK_ZRODEL_MAX);
      for (auto &n : rek.dod.nazwy) n[sizeof(n) - 1] = 0;
      for (auto &z : rek.dod.zr) z = std::min<uint8_t>(z, REK_ZRODEL_MAX - 1);
      if (po_rek) po_rek();
      koc.zmiana = true;
      return;
#ifdef Z_REK_OT
    } else if (h.typ == S_REKOT && chce_rola == M_REKUPERACJA) {
      if (wez_(rek.ot, ile)) rek.ot_kiedy = ms ? ms : 1;
      koc.zmiana = true;
      return;
#endif
    } else {
      if (h.typ == S_HIST && chce_rola != M_ROL) wez_(akw.h, ile);
      koc.zmiana = true;
      return;
    }
    dane_rola_ = chce_rola;
    ost_dane_ = ms ? ms : 1;
    koc.zmiana = true;
  }

  static std::string ip_(const sockaddr_in &a) {
    char t[16] = "";
    inet_ntoa_r(a.sin_addr, t, sizeof(t));
    return t;
  }

  void zglos_(WynikPolecenia w) {
    if (wynik) wynik(w);
  }
  void nowa_sol_() {
    sol_[0] = esp_random();
    sol_[1] = esp_random();
  }
  void potwierdzenie_(bool z_rek, uint32_t id, uint32_t ok) {
    if (!pol_.id || (pol_.co >= P_REK_TRYB) != z_rek || id != pol_.id) return;
    pol_.id = 0;
    zglos_(ok ? W_ZROBIONE : W_ODRZUCONE);
  }
  bool hmac_(const void *dane, size_t ile, uint8_t *podpis) const {
    const mbedtls_md_info_t *md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    return md && klucz.size() >= 32 &&
           mbedtls_md_hmac(md, (const uint8_t *) klucz.data(), klucz.size(), (const uint8_t *) dane, ile, podpis) == 0;
  }
  bool podpisz_(const SyncPolecenie &p, uint8_t *podpis) const { return hmac_(&p, offsetof(SyncPolecenie, podpis), podpis); }

  // v0.35: wspólny ranking gier (wyniki.h); bez klucza synchronizacji każdy moduł ma własny
  void wyniki_gier_(uint32_t ms) {
    if (klucz.size() < 32 || ms < 20000 || ms - ost_wyn_ < 200) return;  // po starcie chwila na Wi-Fi
    if (wyniki.pytaj || ms - ost_pyt_ > 900000) {  // także co 15 min: ktoś mógł spać albo pakiet zginął
      ost_wyn_ = ost_pyt_ = ms;
      wyniki.pytaj = false;
      const uint8_t x = 0;
      return wyslij_(S_CHCE_WYN, &x, 1, wszyscy_());
    }
    if (!wyniki.do_wyslania) {
      if (wyniki.ponow && ms - ost_wyn_ > 3000) wyniki.do_wyslania = wyniki.ponow, wyniki.ponow = 0;
      return;
    }
    ost_wyn_ = ms;
    const int i = __builtin_ctz(wyniki.do_wyslania);
    wyniki.do_wyslania &= ~(1 << i);
    if (i >= GRACZY) return;
    SyncWynik x;
    wyniki.paczka(i, nazwa.c_str(), x);
    if (hmac_(&x, offsetof(SyncWynik, podpis), x.podpis)) wyslij_(S_WYNIK2, &x, sizeof(x), wszyscy_());
    SyncWynikStary s;  // dla modułów do v0.43
    Wyniki::na_stary(x, s);
    if (hmac_(&s, offsetof(SyncWynikStary, podpis), s.podpis)) wyslij_(S_WYNIK, &s, sizeof(s), wszyscy_());
  }
  void wynik_gry_(const SyncNaglowek &h, int ile) {
    SyncWynik x;
    if (nazwa == h.nazwa) return;
    if (h.typ == S_WYNIK) {  // moduł do v0.43
      SyncWynikStary s;
      if (ile != (int) sizeof(s)) return;
      memcpy(&s, buf_ + sizeof(SyncNaglowek), sizeof(s));
      if (s.pelny || !podpis_ok_(&s, offsetof(SyncWynikStary, podpis), s.podpis)) return;
      Wyniki::ze_starego(s, x);
    } else {
      if (ile != (int) sizeof(x)) return;
      memcpy(&x, buf_ + sizeof(SyncNaglowek), sizeof(x));
      if (!podpis_ok_(&x, offsetof(SyncWynik, podpis), x.podpis)) return;
    }
    if (strncmp(x.modul, h.nazwa, sizeof(x.modul)) != 0) return;
    wyniki.przyjmij(x);
    if (wyniki.nowe) ESP_LOGI(TAG_S, "Wyniki gier z %s (miejsce %d)", x.modul, x.miejsce + 1);
  }
  // v0.41: wspólni domownicy (osoby.h). Pakiet powstaje i jest odczytywany wprost w buforze - oszczędność RAM.
  bool szyfr_(SyncOsoba &x) const {  // AES-256-CTR, to samo w obie strony; osobny klucz wyprowadzony z klucza modułów
    static const char CO[] = "bociek osoby 1";
    uint8_t k[32], blok[16] = {}, licznik[16];
    if (!hmac_(CO, sizeof(CO), k)) return false;
    memcpy(licznik, x.iv, sizeof(licznik));  // funkcja go zmienia
    size_t poz = 0;
    mbedtls_aes_context a;
    mbedtls_aes_init(&a);
    const bool ok = mbedtls_aes_setkey_enc(&a, k, 256) == 0 &&
                    mbedtls_aes_crypt_ctr(&a, sizeof(x.t), &poz, licznik, blok, (const uint8_t *) &x.t, (uint8_t *) &x.t) == 0;
    mbedtls_aes_free(&a);
    memset(k, 0, sizeof(k));
    return ok;
  }
  bool podpis_ok_(const void *dane, size_t ile, const uint8_t *podpis) const {
    uint8_t p[32], rozne = 0;
    if (!hmac_(dane, ile, p)) return false;
    for (int i = 0; i < 32; i++) rozne |= p[i] ^ podpis[i];
    return !rozne;
  }
  void domownicy_(uint32_t ms) {
    if (!osoby.wspolne || klucz.size() < 32 || ms < 20000 || ms - ost_os_ < 200) return;
    if (osoby.pora(ms)) {
      ost_os_ = ms;
      const int k = __builtin_ctz(osoby.do_wyslania);
      osoby.do_wyslania &= ~(1 << k);
      static_assert(sizeof(SyncOsoba) + sizeof(SyncNaglowek) <= BUF, "SyncOsoba nie miesci sie w pakiecie");
      SyncOsoba &x = *(SyncOsoba *) (buf_ + sizeof(SyncNaglowek));
      if (k >= OSOB + Osoby::USUNIETYCH || !osoby.paczka(k, x.t)) return;
      esp_fill_random(x.iv, sizeof(x.iv));
      memset(x.modul, 0, sizeof(x.modul));
      strncpy(x.modul, nazwa.c_str(), sizeof(x.modul) - 1);
      if (szyfr_(x) && hmac_(&x, offsetof(SyncOsoba, podpis), x.podpis)) wyslij_(S_OSOBA, &x, sizeof(x), wszyscy_());
    } else if (osoby.oglos || ms - ost_osoby_ >= 60000) {
      ost_os_ = ost_osoby_ = ms;
      osoby.oglos = false;
      SyncOsoby x{};
      x.skrot = osoby.skrot();
      strncpy(x.modul, nazwa.c_str(), sizeof(x.modul) - 1);
      if (hmac_(&x, offsetof(SyncOsoby, podpis), x.podpis)) wyslij_(S_OSOBY, &x, sizeof(x), wszyscy_());
    }
  }
  void osoba_(const SyncNaglowek &h, int ile, uint32_t ms) {
    if (!osoby.wspolne || nazwa == h.nazwa) return;
    if (h.typ == S_OSOBY) {
      SyncOsoby x;
      if (ile != (int) sizeof(x)) return;
      memcpy(&x, buf_ + sizeof(SyncNaglowek), sizeof(x));
      if (podpis_ok_(&x, offsetof(SyncOsoby, podpis), x.podpis)) osoby.slysze(x.skrot, ms);
      return;
    }
    if (ile != (int) sizeof(SyncOsoba)) return;
    SyncOsoba &x = *(SyncOsoba *) (buf_ + sizeof(SyncNaglowek));
    if (!podpis_ok_(&x, offsetof(SyncOsoba, podpis), x.podpis) || strncmp(x.modul, h.nazwa, sizeof(x.modul)) || !szyfr_(x)) return;
    if (osoby.przyjmij(x.t)) ESP_LOGI(TAG_S, "Domownicy: zmiana z %s", h.nazwa);  // bez imienia
    memset((void *) &x.t, 0, sizeof(x.t));
  }
  void wyslij_polecenie_() {
    pol_ost_ = esphome::millis();
    const bool do_rek = pol_.co >= P_REK_TRYB;
    const Modul *m = do_rek ? znajdz(M_REKUPERACJA) : nullptr;
    if (do_rek && !m) return;
    const uint32_t *s = do_rek ? rek.d.sol : b.sol;
    pol_.sol[0] = s[0];
    pol_.sol[1] = s[1];
    if (podpisz_(pol_, pol_.podpis)) wyslij_(S_POLECENIE, &pol_, sizeof(pol_), do_rek ? m->adres : piec_);
  }
  // piec: sprawdzenie podpisu i jednorazowego numeru, wykonanie, potwierdzenie w danych bieżących
  void polecenie_(const SyncNaglowek &n, const sockaddr_in &a) {
    SyncPolecenie p;
    memcpy(&p, buf_ + sizeof(SyncNaglowek), sizeof(p));
    uint8_t podpis[32];
    if (!p.id || !podpisz_(p, podpis)) return;
    uint8_t rozne = 0;
    for (int i = 0; i < 32; i++) rozne |= podpis[i] ^ p.podpis[i];
    if (rozne) {
      ESP_LOGW(TAG_S, "Odrzucone polecenie ze zlym podpisem (%s)", ip_(a).c_str());
      return;
    }
    if (p.id == ost_pol_ || p.sol[0] != sol_[0] || p.sol[1] != sol_[1]) return;  // już wykonane albo stary numer
    ost_pol_ = p.id;
    nowa_sol_();
    ost_wynik_ = wykonaj && !std::isnan(p.wartosc) && wykonaj(n.nazwa, p.co, p.wartosc, p.ts) ? 1 : 0;
    if (rola == M_REKUPERACJA) return wyslij_rek_(a);
    ost_biezace_ = 0;  // potwierdzenie i nowe liczniki od razu
    zmiany_(false);
  }

  bool otworz_(uint32_t ms) {
    if (ost_proba_ && ms - ost_proba_ < 5000) return false;
    ost_proba_ = ms ? ms : 1;
    int s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s < 0) return false;
    int tak = 1;
    ::setsockopt(s, SOL_SOCKET, SO_BROADCAST, &tak, sizeof(tak));
    ::fcntl(s, F_SETFL, ::fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_port = htons(SYNC_PORT);
    a.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(s, (sockaddr *) &a, sizeof(a)) != 0) {
      ::close(s);
      return false;
    }
    gniazdo_ = s;
    ESP_LOGI(TAG_S, "Rola: %s, port UDP %u", podglad ? "podglad" : "piec", SYNC_PORT);
    return true;
  }

  void wyslij_(SyncTyp typ, const void *dane, size_t ile, const sockaddr_in &dokad, uint8_t wersja = SYNC_WERSJA) {
    if (sizeof(SyncNaglowek) + ile > (size_t) BUF) return;
    SyncNaglowek n{};
    n.magic = SYNC_MAGIC;
    n.wersja = wersja;
    n.typ = typ;
    n.dlugosc = ile;
    strncpy(n.nazwa, nazwa.c_str(), sizeof(n.nazwa) - 1);
    memcpy(buf_, &n, sizeof(n));
    if (dane != buf_ + sizeof(n)) memcpy(buf_ + sizeof(n), dane, ile);
    ::sendto(gniazdo_, buf_, sizeof(n) + ile, 0, (const sockaddr *) &dokad, sizeof(dokad));
  }

  // ---- piec ----
  void biezace_() {  // temperatury wpisuje YAML
    b.sol[0] = sol_[0];
    b.sol[1] = sol_[1];
    b.ost_polecenie = ost_pol_;
    b.ost_wynik = ost_wynik_;
    b.kal_gram = koc.kal_gram;
    b.kal_ms = koc.kal_ms_teraz();
    b.kal_imp = koc.kal_imp;
    b.maska = wejscia.maska;
    b.adres = wejscia.adres;
    b.aktywny = koc.aktywny;
    b.pompa = pompa.aktywny;
    b.kalibracja = koc.kalibracja;
    b.zgasl = koc.zgasl;
    b.nie_rusza = koc.nie_rusza;
    for (int i = 0; i < ROL; i++) {
      b.wejscie[i] = (uint8_t) wejscia.wejscie[i].load();
      b.praca[i] = wejscia.praca[i];
      b.odwroc[i] = wejscia.odwroc[i];
    }
    strncpy(b.program, program.c_str(), sizeof(b.program) - 1);
  }
  static uint32_t skrot_(const void *p, size_t n) {
    uint32_t h = 2166136261u;
    for (auto *x = (const uint8_t *) p; n--; x++) h = (h ^ *x) * 16777619u;
    return h;
  }
  void zmiany_(bool wszystko) {
    SyncUstawienia u = ustawienia_();
    const uint32_t teraz[S_TYPOW] = {0, 0, skrot_(koc.s, sizeof(*koc.s)), skrot_(koc.g, sizeof(*koc.g)),
                                     skrot_(koc.d, sizeof(*koc.d)), skrot_(&u, sizeof(u)), (uint32_t) koc.g->ost};
    uint8_t m = 0;
    for (int t = S_STAN; t < S_TYPOW; t++)
      if (wszystko || teraz[t] != skroty_[t]) {
        m |= 1 << t;
        skroty_[t] = teraz[t];
      }
    for (auto &p : podglady_)
      if (p.ost) p.wyslac |= m;
  }
  static SyncUstawienia ustawienia_() {
    SyncUstawienia u;
    memset(&u, 0, sizeof(u));
    u.pompa = pompa.s;
    u.ust = koc.ust;
    return u;
  }
  void porcja_(SyncTyp t, const sockaddr_in &a, uint8_t wer) {
    switch (t) {
      case S_STAN: wyslij_(t, koc.s, sizeof(*koc.s), a, wer); break;
      case S_GODZINY: wyslij_(t, koc.g, sizeof(*koc.g), a, wer); break;
      case S_DODATKI: wyslij_(t, koc.d, sizeof(*koc.d), a, wer); break;
      case S_USTAWIENIA: {
        SyncUstawienia u = ustawienia_();
        wyslij_(t, &u, sizeof(u), a, wer);
        break;
      }
      case S_TEMP: {
        static_assert(sizeof(SyncNaglowek) % 4 == 0, "wyrownanie");
        SyncTemp &x = *(SyncTemp *) (buf_ + sizeof(SyncNaglowek));  // wprost w buforze - oszczednosc RAM
        const int32_t roznica = koc.g->ost - (int32_t) (koc.teraz / 3600);
        const int ds[2] = {koc.ust.ds_woda, koc.ust.ds_powrot};
        for (int c = 0; c < 2; c++)
          for (int i = 0; i < KOC_GODZ; i++) {
            int32_t g = koc.g->ost - i;
            int16_t v = SYNC_BRAK;
            if (g > 0 && ds[c] >= 0) {
              auto w = pogoda::historia.zapytaj(pogoda::DS_PIERWSZY + ds[c], g - roznica, g - roznica + 1);
              if (w.t_ok) v = (int16_t) lroundf(w.tavg * 10);
            }
            if (g >= 0) x.t[c][g % KOC_GODZ] = v;
          }
        wyslij_(t, &x, sizeof(x), a, wer);
        break;
      }
      default: break;
    }
  }
  void widz_(const SyncNaglowek &n, uint8_t ma, const sockaddr_in &a, uint32_t ms) {
    Widz *w = nullptr;
    for (auto &p : podglady_)
      if (p.ost && p.adres.sin_addr.s_addr == a.sin_addr.s_addr) w = &p;
    if (!w) {
      for (auto &p : podglady_)
        if (!p.ost && !w) w = &p;
      if (!w) return;  // komplet podglądów
      *w = {};
      strncpy(w->nazwa, n.nazwa, sizeof(w->nazwa) - 1);
      ESP_LOGI(TAG_S, "Nowy podglad: %s (%s)", w->nazwa, ip_(a).c_str());
      w->wyslac = 0xFF;
    }
    w->wersja = n.wersja;
    w->adres = a;
    w->ost = ms ? ms : 1;
    for (int t = S_STAN; t < S_TYPOW; t++)
      if (!(ma & (1 << t))) w->wyslac |= 1 << t;
  }

  // ---- podgląd ----
  uint32_t podglad_ms_ = 0;  // kiedy ostatnio były potrzebne dane kotła
  bool pamiec_podgladu_() {
    if (!koc.przydziel()) return false;
    if (temp) return true;
    temp = (SyncTemp *) malloc(sizeof(SyncTemp));
    if (!temp) return false;
    for (auto &r : temp->t)
      for (auto &v : r) v = SYNC_BRAK;
    return true;
  }
  template<typename T> bool wez_(T &cel, int ile) {
    if (ile != (int) sizeof(T)) return false;
    memcpy((void *) &cel, buf_ + sizeof(SyncNaglowek), sizeof(T));
    return true;
  }
  void przyjmij_(const SyncNaglowek &n, int ile, const sockaddr_in &a, uint32_t ms) {
    bool ok = false;
    switch (n.typ) {
      case S_BIEZACE:
        ok = wez_(b, ile);
        if (!ok) break;
        b.program[sizeof(b.program) - 1] = 0;
        koc.kal_gram = b.kal_gram;
        koc.kal_ms = b.kal_ms;
        koc.kal_imp = b.kal_imp;
        koc.aktywny = b.aktywny;
        koc.kalibracja = false;  // czas pomiaru przychodzi gotowy
        koc.woda = b.woda;
        koc.zgasl = b.zgasl;
        koc.nie_rusza = b.nie_rusza;
        pompa.aktywny = b.pompa;
        wejscia.maska = b.maska;
        wejscia.adres = b.adres;
        potwierdzenie_(false, b.ost_polecenie, b.ost_wynik);
        for (int i = 0; i < ROL; i++) {
          wejscia.wejscie[i] = std::min<int>(b.wejscie[i], WEJ_BRAK);
          wejscia.praca[i] = b.praca[i];
          wejscia.odwroc[i] = b.odwroc[i];
        }
        break;
      case S_STAN:
        if (!pamiec_podgladu_()) return;
        ok = wez_(*koc.s, ile);
        if (koc.s->dzien < 0) koc.s->dzien = 0;
        break;
      case S_GODZINY:
        if (!pamiec_podgladu_()) return;
        ok = wez_(*koc.g, ile);
        if (koc.g->ost < 0) koc.g->ost = 0;
        break;
      case S_DODATKI:
        if (!pamiec_podgladu_()) return;
        ok = wez_(*koc.d, ile);
        koc.d->ost_tryb &= 3;
        break;
      case S_USTAWIENIA: {
        SyncUstawienia u;
        ok = wez_(u, ile);
        if (!ok) break;
        pompa.s = u.pompa;
        koc.ust = u.ust;
        break;
      }
      case S_TEMP: ok = pamiec_podgladu_() && wez_(*temp, ile); break;
      default: return;
    }
    if (!ok) {
      zla_wersja_ = true;
      return;
    }
    zla_wersja_ = false;
    mam_ |= 1 << n.typ;
    if (!polaczony()) {
      strncpy(nazwa_pieca_, n.nazwa, sizeof(nazwa_pieca_) - 1);
      ESP_LOGI(TAG_S, "Polaczono z piecem: %s (%s)", nazwa_pieca_, ip_(a).c_str());
    }
    piec_ = a;
    ost_odbior_ = ms ? ms : 1;
    koc.zmiana = true;
  }

  void odbierz_(uint32_t ms) {
    for (int i = 0; i < 6; i++) {
      sockaddr_in a = {};
      socklen_t dl = sizeof(a);
      int n = ::recvfrom(gniazdo_, buf_, BUF, 0, (sockaddr *) &a, &dl);
      if (n < (int) sizeof(SyncNaglowek)) return;
      SyncNaglowek h;
      memcpy(&h, buf_, sizeof(h));
      h.nazwa[sizeof(h.nazwa) - 1] = 0;
      int ile = n - (int) sizeof(h);
      if (h.magic != SYNC_MAGIC || h.dlugosc != ile || (h.typ >= S_TYPOW && h.typ < S_POLECENIE) || h.typ >= S_KONIEC) continue;
      if (h.typ >= S_OBECNY) {
        if (h.wersja != SYNC_WERSJA) continue;
        if (h.typ == S_OBECNY && ile == (int) sizeof(SyncObecny)) obecny_(h, a, ms);
        else if (h.typ == S_CHCE) pytanie_(ile, a);
        else if (h.typ == S_NAZWA) nazwa_(h, ile);
        else if (h.typ == S_EKRAN) ekran_(h, ile);
        else if (h.typ == S_NOWOSC) {
          if (ile == 12 && nowosc && nazwa != h.nazwa) {
            char t[12];
            memcpy(t, buf_ + sizeof(h), sizeof(t));
            t[11] = 0;
            nowosc(t);
          }
        }
        #if defined(PLYTKA35R) || defined(Z_LICZNIK)
        else if (h.typ == S_ETAP) {
          SyncEtap x;
          if (ile == (int) sizeof(x) && etap_poboru && nazwa != h.nazwa) memcpy(&x, buf_ + sizeof(h), sizeof(x)), etap_poboru(x, h.nazwa);
        }
        #endif
        else if (h.typ == S_ROZUMIEM) {
          if (ile == 24 && rozumiem) {
            char k[24];
            memcpy(k, buf_ + sizeof(h), sizeof(k));
            const uint8_t rodzaj = (uint8_t) k[23];
            k[23] = 0;
            rozumiem(k, rodzaj);
          }
        }
        else if (h.typ == S_WIADOMOSC) {
          SyncWiadomosc w;
          if (ile == (int) sizeof(w) && wiadomosc && nazwa != h.nazwa) {
            memcpy(&w, buf_ + sizeof(h), sizeof(w));
            wiadomosc(w, h.nazwa);
          }
        }
        else if (h.typ == S_WYNIK || h.typ == S_WYNIK2) wynik_gry_(h, ile);
        else if (h.typ == S_CHCE_WYN) {
          if (nazwa != h.nazwa) wyniki.do_wyslania = (1 << GRACZY) - 1;
        }
        else if (h.typ == S_OSOBY || h.typ == S_OSOBA) osoba_(h, ile, ms);
        else if (h.typ == S_CHCE_CZ) {
          SyncCzujniki x{};
          if (moje_czujniki) moje_czujniki(x), wyslij_(S_CZUJNIKI, &x, sizeof(x), a);
        } else if (h.typ == S_CZUJNIKI) {
          if (strcmp(h.nazwa, wybrany) == 0 && wez_(obce, ile)) {
            for (auto &c : obce.c) c.n[sizeof(c.n) - 1] = 0;
            if (obce.glowny >= pogoda::CZUJNIKI) obce.glowny = -1;
            ost_obce = ms ? ms : 1;
            koc.zmiana = true;
          }
        }
        else odpowiedz_(h, ile, ms);
        continue;
      }
      if (h.typ == S_POLECENIE) {
        if ((!podglad || rola == M_REKUPERACJA) && h.wersja >= SYNC_NAJSTARSZA && h.wersja <= SYNC_WERSJA &&
            ile == (int) sizeof(SyncPolecenie))
          polecenie_(h, a);
        continue;
      }
      if (podglad) {
        if (h.typ == S_SZUKAM) continue;  // własne wołanie albo inny podgląd
        if (polaczony() && a.sin_addr.s_addr != piec_.sin_addr.s_addr) continue;  // trzymamy się jednego pieca
        if (h.wersja != SYNC_WERSJA) zla_wersja_ = true;
        else przyjmij_(h, ile, a, ms);
      } else if (h.typ == S_SZUKAM && ile == 1 && h.wersja >= SYNC_NAJSTARSZA && h.wersja <= SYNC_WERSJA) {
        widz_(h, buf_[sizeof(h)], a, ms);
      }
    }
  }

  bool gotowe_ = false, zla_wersja_ = false;
  int gniazdo_ = -1;
  uint8_t mam_ = 0;
  uint32_t ost_proba_ = 0, ost_odbior_ = 0, ost_wolanie_ = 0, ost_biezace_ = 0, sekundy_ = 0;
  uint32_t skroty_[S_TYPOW] = {};
  sockaddr_in piec_ = {};
  SyncPolecenie pol_{};   // podgląd: polecenie czekające na potwierdzenie (id 0 = brak)
  uint32_t pol_od_ = 0, pol_ost_ = 0;
  char nazwa_pieca_[24] = "";
  static const int WIDZOW = 12;
  Widz podglady_[WIDZOW] = {};
  int nast_widz_ = 0;
  uint32_t nr_obecny_ = 0, ost_chce_cz_ = 0;
  uint32_t ost_obecny_ = 0, ost_chce_ = 0, ost_dane_ = 0;
  uint32_t ost_wyn_ = 0, ost_pyt_ = 0, ost_os_ = 0, ost_osoby_ = 0;
  uint32_t sol_[2] = {}, ost_pol_ = 0, ost_wynik_ = 0;  // przyjmowanie poleceń przez ten moduł
  uint8_t dane_rola_ = M_ROL;
  float bmp_log_ = NAN;  // diagnostyka: ostatnio odebrane ciśnienie z rekuperatora
  int ost_czujnik_ = -1;
  alignas(4) uint8_t buf_[BUF];
  static_assert(sizeof(KocStan) + sizeof(SyncNaglowek) <= BUF, "KocStan nie miesci sie w pakiecie");
  static_assert(sizeof(KocGodziny) + sizeof(SyncNaglowek) <= BUF, "KocGodziny nie miesci sie w pakiecie");
  static_assert(sizeof(KocDod) + sizeof(SyncNaglowek) <= BUF, "KocDod nie miesci sie w pakiecie");
};
inline Synchro sync_modul;
// czujniki pieca w Home Assistancie wysyła tylko moduł, który naprawdę go obsługuje
inline bool ma_piec() { return !sync_modul.podglad; }
// polecenia z innych modułów dla kotła; ustawia je piec.yaml
inline bool (*piec_polecenie)(const char *kto, int co, float v, uint32_t ts) = nullptr;

}  // namespace kolaj
