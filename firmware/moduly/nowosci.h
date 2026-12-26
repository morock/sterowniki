#pragma once
// =====================================================================
//  Aktualizacja ze strony projektu: ekran Info i ponawianie (v0.56)
//
//  Tylko w wersji publicznej (generuj_moduly.py podłącza encję "Oprogramowanie"); w domowej nic nie robi.
//  Dawniej automat próbował tylko raz, w chwili wykrycia nowej wersji, i po nieudanym pobraniu czekał do restartu.
//  Teraz: od razu, po 10 min, 1 h, 6 h, a potem raz na dobę. Liczba prób jest zapisana w pamięci przed każdą próbą,
//  więc wersja, która się zawiesza i cofa, nie wgrywa się w kółko.
//  Moduł na baterii poniżej 30% czeka na ładowarkę (sam; przycisk działa zawsze).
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

#ifndef NOWOSCI_SAMA_LOGIKA
class Nowosci {
 public:
  enum Stan : uint8_t { NIEZNANY, BRAK, JEST, INSTALUJE };  // jak w ESPHome (UpdateState)
  // podłącza wersja publiczna (generuj_moduly.py)
  void (*sprawdz)() = nullptr;
  void (*instaluj)() = nullptr;
  bool (*blad)() = nullptr;
  bool (*autom)() = nullptr;
  bool (*zajete)() = nullptr;  // trwa zapis programu awaryjnego: główny aktualizuje się przez niego, więc czeka

  bool sa() const { return sprawdz != nullptr; }
  void start(const char *moja) {
    moja_ = moja;
    nvs_handle_t h;
    size_t n = sizeof(proby_.z);
    if (nvs_open("nowosci", NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_blob(h, "proby", &proby_.z, &n) != ESP_OK) proby_.z = {};
    nvs_close(h);
  }
  // po każdym udanym sprawdzeniu i przy zmianie stanu
  void stan(int s, const std::string &wersja) {
    stan_ = (Stan) s;
    zmiana_ = esphome::millis();
    if (s != INSTALUJE) wersja_ = wersja, sprawdza_ = 0, nieudane_ = false;
  }
  void tick(uint32_t ms) {
    if (!sa() || ms - ost_ < 1000) return;
    ost_ = ms;
    if (sprawdza_ && (blad() || ms - sprawdza_ > 60000)) sprawdza_ = 0, nieudane_ = true;
    if (stan_ == INSTALUJE && ms - zmiana_ > 30000) stan_ = JEST;  // pobieranie zatrzymuje pętlę, więc tu wgrywania już nie ma
    // po starcie nie było internetu albo strona nie odpowiedziała: co 15 minut, a nie dopiero za 6 godzin
    if (stan_ == NIEZNANY && !sprawdza_ && ms - pytane_ > 900000) pytaj_(ms);
    if (nowsza() && stan_ != INSTALUJE && !zajete_() && autom() && !czeka_na_prad() && !proby_.za(wersja_.c_str(), ms)) wgraj_(ms, false);
    odswiez_(ms);
  }
  void klik(uint32_t ms) {
    if (!sa() || sprawdza_ || stan_ == INSTALUJE || (nowsza() && zajete_())) return;
    if (nowsza()) return wgraj_(ms, true);
    pytaj_(ms);
    odswiez_(ms);
  }
  // u góry ekranu Info i w Ustawienia -> Siec i pogoda
  void buduj(lv_obj_t *l) {
    if (!sa()) return;
    przycisk_ = lv_obj_get_child(u_przycisk_szer(l, "Sprawdz aktualizacje", LV_EVENT_CLICKED, A_NOWOSCI, 0x2E7D32), 0);
    opis_ = u_opis(l, "", 0xE0E6EC);
    lv_obj_add_event_cb(opis_, [](lv_event_t *e) {  // ekran skasowany
      auto *n = (Nowosci *) lv_event_get_user_data(e);
      if (n->opis_ == lv_event_get_target_obj(e)) n->opis_ = n->przycisk_ = nullptr;
    }, LV_EVENT_DELETE, this);
    odswiez_(esphome::millis());
  }

  static bool czeka_na_prad() { return bateria.z_baterii() && bateria.proc < 30; }

 private:
  bool zajete_() const { return zajete && zajete(); }
  bool nowsza() const { return (stan_ == JEST || stan_ == INSTALUJE) && wersja_nowsza(wersja_.c_str(), moja_); }
  void pytaj_(uint32_t ms) {
    pytane_ = ms;
    sprawdza_ = ms | 1;
    nieudane_ = false;
    sprawdz();
  }
  void wgraj_(uint32_t ms, bool recznie) {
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
    if (!autom()) return t + TL("Automatyczne aktualizacje sa wylaczone.");
    if (czeka_na_prad()) return t + TL("Sama wgra sie po podlaczeniu ladowarki.");
    const int n = proby_.ile(wersja_.c_str());
    if (!n) return t;
    const int m = proby_.za(wersja_.c_str(), ms) / 60 + 1;
    return t + (m < 120 ? esphome::str_sprintf(TL("Nieudane proby: %d, nastepna za %d min."), n, m)
                        : esphome::str_sprintf(TL("Nieudane proby: %d, nastepna za %d h."), n, m / 60));
  }
  void odswiez_(uint32_t ms) {
    if (!opis_) return;
    const std::string t = tekst_(ms), p = nowsza() ? std::string(TL("Zainstaluj ")) + wersja_ : std::string(TL("Sprawdz aktualizacje"));
    if (t != lv_label_get_text(opis_)) lv_label_set_text(opis_, t.c_str());
    if (p != lv_label_get_text(przycisk_)) lv_label_set_text(przycisk_, p.c_str());
  }

  const char *moja_ = "";
  std::string wersja_;
  Stan stan_ = NIEZNANY;
  ProbyAktualizacji proby_;
  uint32_t ost_ = 0, sprawdza_ = 0, pytane_ = 0, zmiana_ = 0;
  bool nieudane_ = false;
  lv_obj_t *opis_ = nullptr, *przycisk_ = nullptr;
};
inline Nowosci nowosci;
#endif

}  // namespace kolaj
