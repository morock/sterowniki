#pragma once
// =====================================================================
//  Wiadomości na ekranach modułów (v0.31)
//
//  Home Assistant wysyła wiadomość do jednego modułu (akcja esphome.<nazwa>_wiadomosc).
//  Ten moduł (nadawca) powtarza ją w sieci co 5 s, a pozostałe ją pokazują. Odpowiedź
//  dotknięta na dowolnym module zamyka okno na wszystkich i wraca do nadawcy, a on
//  przekazuje ją do Home Assistanta. "Później" = to samo pytanie za 15 minut.
//  Pakiety nie są podpisane: odpowiedź to tylko informacja, niczym nie steruje.
//  Sama logika, bez ekranu i sieci. Test: narzedzia/test_wiadomosci.cpp
// =====================================================================
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace kolaj {

enum WiadRodzaj : uint8_t { WIAD_OK, WIAD_PYTANIE };
enum WiadWynik : uint8_t { ODP_BRAK, ODP_OK, ODP_TAK, ODP_NIE, ODP_POZNIEJ, ODP_ILE };
static const char *const ODP_TXT[ODP_ILE] = {"brak", "ok", "tak", "nie", "pozniej"};

struct SyncWiadomosc {
  uint32_t id;
  uint8_t zamknij, rodzaj, wynik, rez;
  char tekst[160];
};

class Wiadomosci {
 public:
  static const int MAKS = 4;
  static const uint32_t POWTORKA_MS = 5000, ZNIKA_MS = 20000, POZNIEJ_MS = 900000;
  struct Widoczna {
    uint32_t id;
    uint8_t rodzaj;
    std::string tekst;
    uint32_t ost;
  };
  std::function<void(const SyncWiadomosc &)> wyslij;
  // tylko u nadawcy: tekst, wynik, na którym module odpowiedziano
  std::function<void(const std::string &, uint8_t, const std::string &)> odpowiedz;

  // nowa wiadomość z Home Assistanta; false = za dużo naraz albo pusta
  bool nadaj(uint32_t id, const std::string &tekst, uint8_t rodzaj, uint32_t minuty, uint32_t ms) {
    if (!id || tekst.empty() || moje_.size() >= MAKS) return false;
    moje_.push_back({id, rodzaj, tekst.substr(0, sizeof(SyncWiadomosc::tekst) - 1), ms, minuty * 60000, 0, 0, false});
    return true;
  }
  // co sekundę
  void tick(uint32_t ms) {
    for (size_t i = 0; i < moje_.size();) {
      Moja &m = moje_[i];
      if (ms - m.od >= m.wazna) {
        const Moja x = m;
        moje_.erase(moje_.begin() + i);
        zamknij_(x.id, ODP_BRAK, true);
        if (odpowiedz) odpowiedz(x.tekst, ODP_BRAK, "");
        continue;
      }
      i++;
      if (m.czeka && ms - m.odlozona < POZNIEJ_MS) continue;
      m.czeka = false;
      if (m.nadana && ms - m.nadana < POWTORKA_MS) {
        pokaz_(m.id, m.rodzaj, m.tekst, ms);
        continue;
      }
      m.nadana = ms ? ms : 1;
      pokaz_(m.id, m.rodzaj, m.tekst, ms);
      SyncWiadomosc p{};
      p.id = m.id;
      p.rodzaj = m.rodzaj;
      strncpy(p.tekst, m.tekst.c_str(), sizeof(p.tekst) - 1);
      if (wyslij) wyslij(p);
    }
    for (size_t i = 0; i < widoczne.size();)
      if (ms - widoczne[i].ost > ZNIKA_MS) widoczne.erase(widoczne.begin() + i);  // nadawca zamilkł
      else i++;
    for (auto &z : zamkniete_)
      if (z.powtorek > 0) {
        z.powtorek--;
        wyslij_zamkniecie_(z);
      }
  }
  // dotknięcie na tym module: odpowiedź na pierwszą wiadomość
  void kliknieto(uint8_t wynik, const std::string &ja, uint32_t ms) {
    if (widoczne.empty() || wynik >= ODP_ILE) return;
    const uint32_t id = widoczne[0].id;
    zamknij_(id, wynik, true);
    wyslij_zamkniecie_(zamkniete_.back());
    rozlicz_(id, wynik, ja, ms);
  }
  // pakiet z innego modułu
  void przyjmij(const SyncWiadomosc &p, const std::string &kto, uint32_t ms) {
    if (!p.id || p.wynik >= ODP_ILE) return;
    Zamknieta *z = znajdz_(p.id);
    if (p.zamknij) {
      if (!z) zamknij_(p.id, p.wynik, false);
      rozlicz_(p.id, p.wynik, kto, ms);
      return;
    }
    if (z) {  // nadawca nie dostał odpowiedzi
      if (z->tutaj) z->powtorek = 1;
      return;
    }
    char t[sizeof(p.tekst)];
    memcpy(t, p.tekst, sizeof(t));
    t[sizeof(t) - 1] = 0;
    if (t[0]) pokaz_(p.id, p.rodzaj, t, ms);
  }
  std::vector<Widoczna> widoczne;  // pierwsza jest na ekranie

 private:
  struct Moja {
    uint32_t id;
    uint8_t rodzaj;
    std::string tekst;
    uint32_t od, wazna, nadana, odlozona;
    bool czeka;
  };
  struct Zamknieta {
    uint32_t id;
    uint8_t wynik;
    bool tutaj;
    int powtorek;
  };
  Zamknieta *znajdz_(uint32_t id) {
    for (auto &z : zamkniete_)
      if (z.id == id) return &z;
    return nullptr;
  }
  void pokaz_(uint32_t id, uint8_t rodzaj, const std::string &tekst, uint32_t ms) {
    for (auto &w : widoczne)
      if (w.id == id) {
        w.ost = ms;
        return;
      }
    if (widoczne.size() < MAKS) widoczne.push_back({id, rodzaj, tekst, ms});
  }
  void zamknij_(uint32_t id, uint8_t wynik, bool tutaj) {
    for (size_t i = 0; i < widoczne.size(); i++)
      if (widoczne[i].id == id) {
        widoczne.erase(widoczne.begin() + i);
        break;
      }
    if (zamkniete_.size() >= 12) zamkniete_.erase(zamkniete_.begin());
    zamkniete_.push_back({id, wynik, tutaj, tutaj ? 3 : 0});
  }
  void wyslij_zamkniecie_(const Zamknieta &z) {
    SyncWiadomosc p{};
    p.id = z.id;
    p.zamknij = 1;
    p.wynik = z.wynik;
    if (wyslij) wyslij(p);
  }
  // nadawca: koniec wiadomości albo odłożenie; powtórzona odpowiedź już nic nie znajduje
  void rozlicz_(uint32_t id, uint8_t wynik, const std::string &kto, uint32_t ms) {
    for (size_t i = 0; i < moje_.size(); i++) {
      Moja &m = moje_[i];
      if (m.id != id) continue;
      if (wynik == ODP_POZNIEJ) {  // wróci pod nowym numerem, bo stary jest wszędzie zamknięty
        m.id = m.id * 2654435761u + 1;
        if (!m.id) m.id = 1;
        m.czeka = true;
        m.odlozona = ms;
        m.nadana = 0;
        return;
      }
      const std::string t = m.tekst;
      moje_.erase(moje_.begin() + i);
      if (odpowiedz) odpowiedz(t, wynik, kto);
      return;
    }
  }
  std::vector<Moja> moje_;
  std::vector<Zamknieta> zamkniete_;
};
inline Wiadomosci wiadomosci;

}  // namespace kolaj
