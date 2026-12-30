#pragma once
// =====================================================================
//  Aktualizacja ze strony projektu: ekran Info i ponawianie (v0.56)
//
//  Tylko w wersji publicznej (generuj_moduly.py podłącza encję "Oprogramowanie"); w domowej nic nie robi.
//  Dawniej automat próbował tylko raz, w chwili wykrycia nowej wersji, i po nieudanym pobraniu czekał do restartu.
//  Teraz: od razu, po 10 min, 1 h, 6 h, a potem raz na dobę. Liczba prób jest zapisana w pamięci przed każdą próbą,
//  więc wersja, która się zawiesza i cofa, nie wgrywa się w kółko.
//  Moduł na baterii poniżej 3,4 V sam czeka na ładowarkę; z przycisku wgra po ostrzeżeniu i drugim dotknięciu (v0.70).
// =====================================================================
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace kolaj {

// "0.56" albo "0.56-43.07" (program, potem dopisek płytki): czy a jest nowsza niż b
inline bool wersja_nowsza(const char *a, const char *b) {
  auto liczby = [](const char *s, int *v) {
    for (int i = 0; i < 5; i++) v[i] = 0;
    sscanf(s, "%d.%d.%d", &v[0], &v[1], &v[2]);
    const char *m = strchr(s, '-');
    if (m) sscanf(m + 1, "%d.%d", &v[3], &v[4]);
  };
  int x[5], y[5];
  liczby(a, x), liczby(b, y);
  for (int i = 0; i < 5; i++)
    if (x[i] != y[i]) return x[i] > y[i];
  return false;
}

struct ProbyAktualizacji {
  struct Zapis {
    uint32_t wersja = 0;  // skrót numeru wersji, której dotyczą próby
    uint32_t ile = 0;
  } z;
  uint32_t od = 0;  // ostatnia próba (millis); 0 = od startu modułu

  static uint32_t skrot(const char *s) {
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (uint8_t) *s++) * 16777619u;
    return h;
  }
  int ile(const char *wersja) const { return z.wersja == skrot(wersja) ? z.ile : 0; }
  // za ile sekund następna próba (0 = już)
  uint32_t za(const char *wersja, uint32_t ms) const {
    static const uint32_t PRZERWA[] = {0, 600, 3600, 6 * 3600, 24 * 3600};
    const int n = ile(wersja);
    const uint32_t trzeba = PRZERWA[n < 4 ? n : 4], minelo = (ms - od) / 1000;
    return minelo >= trzeba ? 0 : trzeba - minelo;
  }
  void proba(const char *wersja, uint32_t ms) {
    z.ile = ile(wersja) + 1;
    z.wersja = skrot(wersja);
    od = ms;
  }
};

// v0.66: moduły mówią sobie, że na stronie jest nowa wersja. Wiadomość znaczy tylko "sprawdź stronę": nie ma w niej adresu
// ani pliku, a program i tak pochodzi ze strony i ma sprawdzaną sumę. Fałszywa nic nie da, najwyżej jedno sprawdzenie na pół godziny.
struct Pogloski {
  bool wl = false;
  char wersja[12] = "";  // ostatnio usłyszana
  uint32_t ost = 0;      // kiedy z tego powodu sprawdzaliśmy stronę
  bool sprawdzic(const char *w, const char *moja, uint32_t ms) {
    if (!wl || !wersja_nowsza(w, moja) || strcmp(w, wersja) == 0 || (ost && ms - ost < 1800000)) return false;
    snprintf(wersja, sizeof(wersja), "%s", w);
    ost = ms | 1;
    return true;
  }
};

// v0.78: czy pora zajrzeć na stronę; pytane = kiedy ostatnio (0 = jeszcze nie)
inline bool kiedy_pytac(uint32_t pytane, bool nieznane, uint32_t ms) {
  if (!pytane) return ms > 90000;
  return ms - pytane > (nieznane ? 900000u : 6u * 3600000u);
}

// v0.95: samo sprawdzenie strony zabiera na chwilę ok. 31 kB (Mobilna1: z 33 zostały 2), więc automat czeka na zapas RAM-u.
// Po 10 minutach czekania wystarcza mniejszy, a po 2 godzinach pyta mimo wszystko, żeby moduł nie został bez aktualizacji.
inline bool ram_na_strone(uint32_t wolny, uint32_t czekam) {
  return wolny >= (czekam > 2 * 3600000u ? 0u : czekam > 600000 ? 37u * 1024 : 42u * 1024);
}

// v0.82: gdy ktoś sam sprawdził stronę, moduł pyta "Aktualizowac?" i nie zaczyna bez odpowiedzi. "Pozniej" = automat za 6 godzin;
// bez odpowiedzi automat wraca po 10 minutach bez dotykania ekranu.
struct PytanieAkt {
  static const uint32_t CISZA = 600000, POZNIEJ = 6 * 3600000u;
  bool pyta = false;
  uint32_t od = 0, odlozone = 0;  // millis; 0 = nie
  void zadaj(uint32_t ms) { pyta = true, od = ms, odlozone = 0; }
  void pozniej(uint32_t ms) { pyta = false, odlozone = ms | 1; }
  void koniec() { pyta = false, odlozone = 0; }
  // czy automat ma czekać; cisza = od ilu ms nikt nie dotyka ekranu
  bool czeka(uint32_t ms, uint32_t cisza) {
    if (pyta && ms - od >= CISZA && cisza >= CISZA) pyta = false;
    if (odlozone && ms - odlozone >= POZNIEJ) odlozone = 0;
    return pyta || odlozone;
  }
};

// v0.94: co zmieniają wersje nowsze od naszej. s = "summary" z manifestu (narzedzia/zmiany.py): wiersze "v0.94: tekst"
// i dalsze punkty tej samej wersji, najnowsza pierwsza; po "#en" to samo po angielsku.
inline std::string zmiany_od(const std::string &s, const char *moja, bool en) {
  std::string w;
  const size_t g = s.find("\n#en\n");
  size_t a = 0, koniec = std::min(g, s.size());
  if (en && g != std::string::npos) a = g + 5, koniec = s.size();
  for (bool bierz = false; a < koniec;) {
    const size_t b = std::min(s.find('\n', a), koniec);
    const std::string x = s.substr(a, b - a);
    const size_t d = x.find(": ");
    if (x.size() > 2 && x[0] == 'v' && x[1] >= '0' && x[1] <= '9' && d != std::string::npos && d < 14) {
      if (!(bierz = wersja_nowsza(x.substr(1, d - 1).c_str(), moja))) break;
      w += x.substr(0, d) + "\n" + x.substr(d + 2) + "\n";
    } else if (bierz && !x.empty()) {
      w += x + "\n";
    }
    a = b + 1;
  }
  return w;
}

#ifndef NOWOSCI_SAMA_LOGIKA
class Nowosci {
 public:
  enum Stan : uint8_t { NIEZNANY, BRAK, JEST, INSTALUJE };  // jak w ESPHome (UpdateState)
  // podłącza wersja publiczna (generuj_moduly.py)
  void (*sprawdz)() = nullptr;
  void (*instaluj)() = nullptr;
  bool (*blad)() = nullptr;
  bool (*autom)() = nullptr;
  void (*powiedz)(const char *wersja) = nullptr;  // do innych modułów (synchro.h)
  void (*klik_zajete)() = nullptr;
  // v0.78: 0 = nie ma sieci, 1 = jest, 2 = jest i nic innego się nie dzieje (szyfrowane połączenie zabiera na chwilę ok. 28 kB RAM)
  int (*chwila)() = nullptr;
  bool (*zajete)() = nullptr;  // trwa zapis programu awaryjnego: główny aktualizuje się przez niego, więc czeka

  bool sa() const { return sprawdz != nullptr; }
  void start(const char *moja) {
    moja_ = moja;
    nvs_handle_t h;
    size_t n = sizeof(proby_.z);
    if (nvs_open("nowosci", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "proby", &proby_.z, &n) != ESP_OK) proby_.z = {};
    int8_t x = 0;
    pogl_.wl = nvs_get_i8(h, "modulom", &x) == ESP_OK && x;
    nvs_close(h);
  }
  // po każdym udanym sprawdzeniu i przy zmianie stanu
  void stan(int s, const std::string &wersja, [[maybe_unused]] const std::string &opis = "") {
    stan_ = (Stan) s;
    zmiana_ = esphome::millis();
    if (s != INSTALUJE) wersja_ = wersja, koniec_(), nieudane_ = false;
    if (s != INSTALUJE && z_reki_ && nowsza()) pyt_.zadaj(zmiana_);
    if (s != INSTALUJE) z_reki_ = false;
#ifdef Z_REK_OT
    if (s != INSTALUJE && !opis.empty()) {
      zmiany_ = nowsza() ? zmiany_od(opis, moja_, jezyk() == 1) : std::string();
      if (przerysuj) przerysuj();
    }
#endif
    if (nowsza() && powiedziane_ != wersja_) powiem_ = 3;
  }
  void tick(uint32_t ms) {
    if (!sa() || ms - ost_ < 1000) return;
    ost_ = ms;
    if (sprawdza_ && (blad() || ms - sprawdza_ > 60000)) koniec_(), nieudane_ = true, z_reki_ = false;
    if (stan_ == INSTALUJE && ms - zmiana_ > 30000) stan_ = JEST;  // pobieranie zatrzymuje pętlę, więc tu wgrywania już nie ma
    // v0.78: pierwszy raz 90 s po starcie, potem co 6 godzin (bez internetu albo odpowiedzi co 15 minut), w spokojnej chwili;
    // gdy przez 10 minut takiej nie ma, to mimo wszystko
    if (!sprawdza_ && stan_ != INSTALUJE && kiedy_pytac(pytane_, stan_ == NIEZNANY || nieudane_, ms) && chwila) {
      if (!czeka_ms_) czeka_ms_ = ms | 1;
      const int c = chwila();
      const uint32_t czekam = (int32_t) (ms - czeka_ms_) > 0 ? ms - czeka_ms_ : 0;
      if ((c == 2 || (c == 1 && czekam > 600000)) && ram_na_strone(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), czekam)) pytaj_(ms);
    }
    const bool czeka = pyt_.czeka(ms, lv_display_get_inactive_time(nullptr));
    if (nowsza() && stan_ != INSTALUJE && !czeka && !(powiem_ && pogl_.wl) && !zajete_() && autom() && !czeka_na_prad() && !proby_.za(wersja_.c_str(), ms)) wgraj_(ms, false);
    if (powiem_ && pogl_.wl && powiedz && ms - powiem_ms_ >= 5000) {  // trzy razy co 5 s, bo pakiet bez potwierdzenia może zginąć
      powiem_ms_ = ms;
      powiem_--;
      powiedziane_ = wersja_;
      powiedz(wersja_.c_str());
    }
    odswiez_(ms);
  }
  // inny moduł w domu widział nowszą wersję
  void slysze(const char *wersja, uint32_t ms) {
    if (sa() && !sprawdza_ && !nowsza() && pogl_.sprawdzic(wersja, moja_, ms)) pytaj_(ms);
  }
  void modulom() {  // przełącznik
    pogl_.wl = !pogl_.wl;
    if (pogl_.wl && nowsza()) powiem_ = 3;
    nvs_handle_t h;
    if (nvs_open("nowosci", NVS_READWRITE, &h) != ESP_OK) return;
    if (nvs_set_i8(h, "modulom", pogl_.wl) == ESP_OK) nvs_commit(h);
    nvs_close(h);
  }
  // Ustawienia -> Siec i pogoda
  void buduj_siec(lv_obj_t *l) {
    if (!sa()) return;
    buduj(l);
    u_przycisk_szer(l, pogl_.wl ? "Nowosci miedzy modulami: TAK" : "Nowosci miedzy modulami: NIE", LV_EVENT_CLICKED, A_NOWOSCI_SIEC, pogl_.wl ? 0x1E88E5 : 0);
    u_opis(l, "TAK: modul, ktory pierwszy znajdzie nowa wersje na stronie, powie o niej pozostalym. NIE: kazdy sprawdza sam, po starcie i co 6 godzin.");
  }
  void klik(uint32_t ms) {
    if (!sa() || sprawdza_ || stan_ == INSTALUJE) return;
    if (nowsza() && zajete_()) {
      if (klik_zajete) klik_zajete();
      return;
    }
    if (nowsza() && malo_pradu() && !(ostrzezony_(ms) && ms - ostrzegl_ > 1000)) {  // szybkie podwójne stuknięcie to jeszcze nie zgoda
      ostrzegl_ = ms ? ms : 1;
      odswiez_(ms);
      return;
    }
    if (nowsza()) return wgraj_(ms, true);
    z_reki_ = true;
    pytaj_(ms);
    odswiez_(ms);
  }
#ifdef Z_REK_OT
  void (*przerysuj)() = nullptr;
  void (*zmien_auto)() = [] {};
  // Ustawienia -> Aktualizacje (v0.94)
  void buduj_dzial(lv_obj_t *l) {
    buduj(l);
    if (nowsza() && !zmiany_.empty()) {
      u_opis(l, "Co zmieni aktualizacja:", 0x8FD3FF);
      zm_wiersze(l, zmiany_);
    }
    if (sa()) {
      const bool a = autom();
      u_przycisk_szer(l, a ? "Aktualizuj automatycznie: TAK" : "Aktualizuj automatycznie: NIE", LV_EVENT_CLICKED, A_AKT_AUTO, a ? 0x1E88E5 : 0);
      u_przycisk_szer(l, pogl_.wl ? "Nowosci miedzy modulami: TAK" : "Nowosci miedzy modulami: NIE", LV_EVENT_CLICKED, A_NOWOSCI_SIEC, pogl_.wl ? 0x1E88E5 : 0);
      u_opis(l, "TAK: modul, ktory pierwszy znajdzie nowa wersje na stronie, powie o niej pozostalym. NIE: kazdy sprawdza sam, po starcie i co 6 godzin.");
    } else {
      u_opis(l, (std::string(TL("Masz wersje ")) + kui.wersja + TL(". Ten program nie aktualizuje sie ze strony.")).c_str());
    }
    u_przycisk_szer(l, "Co nowego: historia zmian", LV_EVENT_CLICKED, A_CONOWEGO);
  }
  void pozniej(uint32_t ms) {
    pyt_.pozniej(ms);
    odswiez_(ms);
  }
#endif
  // u góry ekranu Info i w Ustawienia -> Siec i pogoda
  void buduj(lv_obj_t *l) {
    if (!sa()) return;
    przycisk_ = lv_obj_get_child(u_przycisk_szer(l, "Sprawdz aktualizacje", LV_EVENT_CLICKED, A_NOWOSCI, 0x2E7D32), 0);
    opis_ = u_opis(l, "", 0xE0E6EC);
    lv_obj_add_event_cb(opis_, [](lv_event_t *e) {  // ekran skasowany
      auto *n = (Nowosci *) lv_event_get_user_data(e);
      if (n->opis_ == lv_event_get_target_obj(e)) n->opis_ = n->przycisk_ = nullptr;
    }, LV_EVENT_DELETE, this);
#ifdef Z_REK_OT  // na zwykłej 2,8" nie ma miejsca; tam wystarczy, że automat czeka
    pozniej_ = u_przycisk_szer(l, "Pozniej", LV_EVENT_CLICKED, A_NOWOSCI_POZNIEJ);
    lv_obj_add_flag(pozniej_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(pozniej_, [](lv_event_t *e) {
      auto *n = (Nowosci *) lv_event_get_user_data(e);
      if (n->pozniej_ == lv_event_get_target_obj(e)) n->pozniej_ = nullptr;
    }, LV_EVENT_DELETE, this);
#endif
    odswiez_(esphome::millis());
  }

  static bool malo_pradu() { return bateria.z_baterii() && bateria.na_ogniwo() < 3.4f; }
  // zaraz po starcie miernik jeszcze nic nie zmierzył, a sprawdzenie strony bywa szybsze (Mobilna1, 0.69)
  static bool czeka_na_prad() { return malo_pradu() || (bateria.wl && !bateria.jest() && esphome::millis() < 60000); }

 private:
  bool zajete_() const { return zajete && zajete(); }
  bool ostrzezony_(uint32_t ms) const { return ostrzegl_ && ms - ostrzegl_ < 20000; }
  bool nowsza() const { return (stan_ == JEST || stan_ == INSTALUJE) && wersja_nowsza(wersja_.c_str(), moja_); }
  void pytaj_(uint32_t ms) {
    pytane_ = sprawdza_ = ms | 1;
    czeka_ms_ = 0;
    nieudane_ = false;
    ram_ = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    heap_caps_monitor_local_minimum_free_size_start();
    sprawdz();
  }
  // ile RAM-u zabrało sprawdzanie: do logu, a zwykły licznik najmniejszego stanu wraca do siebie
  void koniec_() {
    if (sprawdza_ && ram_) {
      const size_t m = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      heap_caps_monitor_local_minimum_free_size_stop();
      ESP_LOGI("nowosci", "Sprawdzanie strony: wolny RAM %u kB, najmniej %u kB", (unsigned) (ram_ / 1024), (unsigned) (m / 1024));
      ram_ = 0;
    }
    sprawdza_ = 0;
  }
  void wgraj_(uint32_t ms, bool recznie) {
    pyt_.koniec();
    proby_.proba(wersja_.c_str(), ms);
    nvs_handle_t h;
    if (nvs_open("nowosci", NVS_READWRITE, &h) == ESP_OK) {
      nvs_set_blob(h, "proby", &proby_.z, sizeof(proby_.z));
      nvs_commit(h);
      nvs_close(h);
    }
    pogoda::loguj(pogoda::K_INFO, std::string(recznie ? TL("Aktualizacja z ekranu do ") : TL("Aktualizacja do ")) + wersja_ +
                  esphome::str_sprintf(TL(", proba %d"), (int) proby_.z.ile), koc.czas_ok ? koc.teraz : 0);
    instaluj();
  }
  std::string tekst_(uint32_t ms) const {
    if (sprawdza_) return TL("Sprawdzam...");
    if (zajete_()) return TL("Aktualizuje program awaryjny, ok. minuty...");
    if (nieudane_) return TL("Nie udalo sie sprawdzic. Czy modul ma internet?");
    if (stan_ == NIEZNANY) return std::string(TL("Masz wersje ")) + moja_ + TL(". Nowej jeszcze nie szukalem.");
    if (!nowsza()) return std::string(TL("Masz najnowsza wersje: ")) + moja_;
    std::string t = std::string(TL("Jest nowa wersja ")) + wersja_ + TL(", masz ") + moja_ + ". ";
    if (malo_pradu() && ostrzezony_(ms))
      return esphome::str_sprintf(TL("Bateria %.2f V: modul moze zgasnac w trakcie. Najlepiej podlacz ladowarke albo dotknij jeszcze raz, zeby wgrac mimo to."), bateria.na_ogniwo());
#ifdef Z_REK_OT
    if (pyt_.pyta) return t + TL("Aktualizowac?");
    if (pyt_.odlozone && autom()) return t + TL("Odlozone: sama wgra sie za kilka godzin.");
#endif
    if (!autom()) return t + TL("Automatyczne aktualizacje sa wylaczone.");
    if (malo_pradu()) return t + TL("Bateria slaba: sama wgra sie po podlaczeniu ladowarki.");
    const int n = proby_.ile(wersja_.c_str());
    if (!n) return t;
    const int m = proby_.za(wersja_.c_str(), ms) / 60 + 1;
    return t + (m < 120 ? esphome::str_sprintf(TL("Nieudane proby: %d, nastepna za %d min."), n, m)
                        : esphome::str_sprintf(TL("Nieudane proby: %d, nastepna za %d h."), n, m / 60));
  }
  void odswiez_(uint32_t ms) {
    if (!opis_) return;
    const std::string t = tekst_(ms), p = nowsza() && malo_pradu() && ostrzezony_(ms) ? std::string(TL("Wgraj mimo to"))
                                               : nowsza() ? std::string(TL("Aktualizuj do ")) + wersja_ : std::string(TL("Sprawdz aktualizacje"));
    if (t != lv_label_get_text(opis_)) lv_label_set_text(opis_, t.c_str());
    if (p != lv_label_get_text(przycisk_)) lv_label_set_text(przycisk_, p.c_str());
#ifdef Z_REK_OT
    if (pozniej_) lv_obj_set_flag(pozniej_, LV_OBJ_FLAG_HIDDEN, !(pyt_.pyta && nowsza()));
#endif
  }

  const char *moja_ = "";
  std::string wersja_;
  Stan stan_ = NIEZNANY;
  ProbyAktualizacji proby_;
  Pogloski pogl_;
  PytanieAkt pyt_;
  bool z_reki_ = false;  // sprawdzanie zlecił człowiek
  std::string powiedziane_;
  uint8_t powiem_ = 0;
  uint32_t ostrzegl_ = 0;  // kiedy pokazaliśmy ostrzeżenie o słabej baterii
  uint32_t powiem_ms_ = 0;
  uint32_t ost_ = 0, sprawdza_ = 0, pytane_ = 0, zmiana_ = 0, czeka_ms_ = 0;
  size_t ram_ = 0;
  bool nieudane_ = false;
  lv_obj_t *opis_ = nullptr, *przycisk_ = nullptr;
#ifdef Z_REK_OT
  std::string zmiany_;  // od naszej wersji do tej ze strony
  lv_obj_t *pozniej_ = nullptr;
#endif
};
inline Nowosci nowosci;
#endif

}  // namespace kolaj
