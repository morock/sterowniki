#pragma once
// =====================================================================
//  Potwierdzanie ostrzeżeń wspólne dla wszystkich modułów (v0.30)
//
//  "Rozumiem" na jednym module zamyka okno i ucisza dźwięk na wszystkich.
//  - Potwierdza się konkretne ostrzeżenie modułu, a nie cały moduł: "Malo wegla"
//    nie zasłania późniejszego "PIEC CHYBA ZGASL".
//  - Moduł, który ostrzega, pamięta potwierdzenie i rozgłasza je razem z ostrzeżeniem
//    (bit OST_WIDZIANE), więc uciszają się też moduły włączone później.
//  - Moduł, na którym kliknięto, powtarza potwierdzenie, aż tamten je przyjmie.
//  Sama logika, bez ekranu i sieci. Test: narzedzia/test_ostrzezenia.cpp
// =====================================================================
#include <cstdint>
#include <string>
#include <vector>

namespace kolaj {

static const uint8_t OST_WIDZIANE = 0x80;          // w polu alarm ogłoszenia; starsze wersje widzą zwykły alarm
static const uint32_t OST_PAMIEC_MS = 600000;      // tyle ostrzeżenie może zniknąć i wrócić już potwierdzone
static const uint32_t OST_POWTORKA_MS = 3000;
static const int OST_POWTOREK = 10;

// Rodzaj ostrzeżenia z jego opisu: liczą się tylko litery, więc zmiana kg albo temperatury nic nie zmienia. 1-127.
inline uint8_t ost_rodzaj(const std::string &opis) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < opis.size() && i < 41; i++) {  // opis w sieci ma 41 znaków
    const char c = opis[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) h = (h ^ (uint8_t) c) * 16777619u;
  }
  return 1 + (h ^ h >> 16) % 127;
}

class Ostrzezenia {
 public:
  // co sekundę: poczatek(), dodaj() dla każdego trwającego ostrzeżenia, koniec()
  void poczatek(uint32_t ms) {
    ms_ = ms;
    teraz_.clear();
    tekst.clear();
    maska = 0;
  }
  // klucz = nazwa sieciowa modułu; bit = miejsce w masce dźwięku; flagi = pole alarm z ogłoszenia
  void dodaj(const std::string &klucz, const std::string &kto, const std::string &opis, uint32_t bit, uint8_t flagi = 0) {
    const uint8_t r = ost_rodzaj(opis);
    teraz_.push_back({klucz, r});
    Wpis *w = znajdz_(klucz, r);
    if (!w && (flagi & OST_WIDZIANE)) w = potwierdz_(klucz, r, 0);
    if (w) {
      w->ost = ms_;
      if (flagi & OST_WIDZIANE) w->przyjete = true, w->prob = 0;
      else w->przyjete = false;
      return;
    }
    tekst += (tekst.empty() ? "" : "\n") + kto + ": " + opis;
    maska |= bit;
  }
  void koniec() {
    for (size_t i = 0; i < potw_.size();)
      if (ms_ - potw_[i].ost > OST_PAMIEC_MS) potw_.erase(potw_.begin() + i);
      else i++;
  }
  // "Rozumiem" na tym module: wszystko, co teraz widać
  void kliknieto() {
    for (const auto &t : teraz_)
      if (!znajdz_(t.klucz, t.rodzaj)) potwierdz_(t.klucz, t.rodzaj, 1);
    tekst.clear();
    maska = 0;
  }
  // "Rozumiem" z innego modułu; rodzaj 0 = starsza wersja, która go nie podaje
  void przyjmij(const std::string &klucz, uint8_t rodzaj) {
    for (const auto &t : teraz_)
      if (t.klucz == klucz && (!rodzaj || t.rodzaj == rodzaj) && !znajdz_(t.klucz, t.rodzaj)) potwierdz_(t.klucz, t.rodzaj, 0);
  }
  bool widziane(const std::string &klucz, const std::string &opis) { return znajdz_(klucz, ost_rodzaj(opis)) != nullptr; }
  // co wysłać teraz: potwierdzenia kliknięte tutaj, których ostrzegający moduł jeszcze nie przyjął
  template<typename F> void do_wyslania(F wyslij) {
    for (auto &w : potw_) {
      if (!w.tutaj || w.przyjete || w.prob >= OST_POWTOREK || (w.prob && ms_ - w.wyslano < OST_POWTORKA_MS)) continue;
      if (ms_ != w.ost) continue;  // ostrzeżenie już nie trwa
      w.prob++;
      w.wyslano = ms_;
      wyslij(w.klucz, w.rodzaj);
    }
  }
  std::string tekst;    // niepotwierdzone, po jednym w linii; puste = nie ma czego pokazywać
  uint32_t maska = 0;   // niepotwierdzone, dla dźwięku

 private:
  struct Trwa {
    std::string klucz;
    uint8_t rodzaj;
  };
  struct Wpis {
    std::string klucz;
    uint8_t rodzaj;
    bool tutaj, przyjete;
    int prob;
    uint32_t ost, wyslano;
  };
  Wpis *znajdz_(const std::string &k, uint8_t r) {
    for (auto &w : potw_)
      if (w.rodzaj == r && w.klucz == k) return &w;
    return nullptr;
  }
  Wpis *potwierdz_(const std::string &k, uint8_t r, bool tutaj) {
    potw_.push_back({k, r, tutaj, false, 0, ms_, 0});
    return &potw_.back();
  }
  std::vector<Trwa> teraz_;
  std::vector<Wpis> potw_;
  uint32_t ms_ = 0;
};
inline Ostrzezenia ostrz;

}  // namespace kolaj
