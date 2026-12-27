// =====================================================================
//  Trasy GPX z karty SD na komputer w domu (v0.75). Odbiera program narzedzia/trasy_odbior.py.
//  Wyłączone, dopóki ktoś nie wpisze kodu z komputera. Moduł pyta w swojej sieci (UDP), a plik wysyła dopiero
//  temu, kto udowodni, że zna kod (HMAC). W obcej sieci nikt nie odpowie, więc nic nie wyjdzie.
//  Wszystko małymi kawałkami w pętli programu: karta SD i miernik baterii mają wspólny pin.
//  Wysłany plik zostaje na karcie w trasy/wyslane.
// =====================================================================
#pragma once
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <memory>
#include <string>
#include <sys/stat.h>
#include "gps_siec.h"

namespace gps {

class Wysylka {
 public:
  static const int PORT = 45029;
  std::string katalog;  // .../trasy
  std::string kod, modul;
  int czeka = -1, wyslane = 0;  // -1 = karta jeszcze nieczytana
  enum Wynik : uint8_t { NIC, OK, BRAK_KOMPUTERA, ZLY_KOD, PRZERWANE, BRAK_PAMIECI } wynik = NIC;
  bool trwa() const { return stan_ != WOLNE; }
  void teraz() { kiedy_ = 0, ma_termin_ = false; }

  // wolno = włączone, jest Wi-Fi i karta, auto stoi. true = zmienił się wynik
  bool tick(uint32_t ms, bool wolno) {
    if (!wolno || kod.size() < 6) {
      if (trwa()) zakoncz_(PRZERWANE, ms);
      byl_ = false;
      return false;
    }
    if (!byl_) byl_ = true, termin_(ms, 15000);  // chwila po połączeniu z siecią
    switch (stan_) {
      case WOLNE:
        if (ma_termin_ && (int32_t) (ms - kiedy_) < 0) return false;
        if (!znajdz_plik_()) return termin_(ms, 600000), false;
        return zapytaj_(ms);
      case PYTANIE: return odpowiedz_(ms);
      case LACZENIE: {
        const int s = s_.polaczony();
        if (s > 0) stan_ = NAGLOWEK;
        else if (s < 0 || ms - od_ > 5000) return zakoncz_(PRZERWANE, ms);
        return false;
      }
      case NAGLOWEK:
      case DANE: return wysylaj_(ms);
      case POTWIERDZENIE: return potwierdz_(ms);
    }
    return false;
  }

 private:
  enum Stan : uint8_t { WOLNE, PYTANIE, LACZENIE, NAGLOWEK, DANE, POTWIERDZENIE } stan_ = WOLNE;
  static const int KAWALEK = 1024;
  Gniazdo s_;
  Podpis hmac_;
  FILE *f_ = nullptr;
  std::unique_ptr<uint8_t[]> buf_;
  int w_buf_ = 0, poszlo_ = 0;
  long zostalo_ = 0;
  uint32_t kiedy_ = 0, od_ = 0;
  bool byl_ = false, ma_termin_ = false;
  int proba_ = 0;
  std::string plik_, los_, stopka_;

  void termin_(uint32_t ms, uint32_t za) { kiedy_ = ms + za, ma_termin_ = true; }
  bool zakoncz_(Wynik w, uint32_t ms) {
    if (f_) fclose(f_), f_ = nullptr;
    s_.zamknij();
    hmac_.koniec();
    buf_.reset();
    stan_ = WOLNE;
    wynik = w;
    // po udanym następny plik od razu; bez komputera pytamy rzadko
    termin_(ms, w == OK ? 500 : w == PRZERWANE ? 60000 : 600000);
    return true;
  }
  bool znajdz_plik_() {
    plik_.clear();
    czeka = 0;
    DIR *d = opendir(katalog.c_str());
    if (!d) return false;
    while (dirent *e = readdir(d)) {
      const std::string n = e->d_name;
      if (n.size() < 5 || n.size() > 40 || n.compare(n.size() - 4, 4, ".gpx") != 0) continue;
      czeka++;
      if (plik_.empty() || n < plik_) plik_ = n;
    }
    closedir(d);
    return czeka > 0;
  }
  bool zapytaj_(uint32_t ms) {
    los_ = losowe_hex();
    if (!s_.rozglos(PORT, "BOCIEK-TRASY? " + los_)) return zakoncz_(PRZERWANE, ms);
    od_ = ms, proba_ = 1;
    stan_ = PYTANIE;
    return false;
  }
  // "BOCIEK-TRASY! <port> <podpis(kod, "serwer" + los)>"
  bool odpowiedz_(uint32_t ms) {
    std::string t, ip;
    bool obcy = false;
    while (s_.odbierz(t, ip)) {
      int port = 0;
      char p[65] = {};
      if (sscanf(t.c_str(), "BOCIEK-TRASY! %d %64s", &port, p) != 2 || port <= 0 || port > 65535) continue;
      if (!rowne(Podpis::razem(kod, "serwer" + los_), p)) {
        obcy = true;
        continue;
      }
      s_.zamknij();
      struct stat st;
      const std::string pelna = katalog + "/" + plik_;
      if (stat(pelna.c_str(), &st) != 0 || !(f_ = fopen(pelna.c_str(), "rb"))) return zakoncz_(PRZERWANE, ms);
      buf_.reset(new (std::nothrow) uint8_t[KAWALEK]);
      if (!buf_) return zakoncz_(BRAK_PAMIECI, ms);
      zostalo_ = st.st_size;
      std::string m;
      for (char c : modul) m += isalnum((unsigned char) c) || c == '-' ? c : '_';
      const std::string n = "TRASA " + los_ + " " + (m.empty() ? "modul" : m) + " " + plik_ + " " + std::to_string(zostalo_) + "\n";
      hmac_.start(kod);
      hmac_.dodaj(n.data(), n.size());
      memcpy(buf_.get(), n.data(), w_buf_ = n.size());
      poszlo_ = 0;
      if (!s_.polacz(ip, port)) return zakoncz_(PRZERWANE, ms);
      od_ = ms;
      stan_ = LACZENIE;
      return false;
    }
    if (obcy) return zakoncz_(ZLY_KOD, ms);
    if (ms - od_ < 1500u * proba_) return false;
    if (proba_++ < 3) return s_.rozglos(PORT, "BOCIEK-TRASY? " + los_), false;
    return zakoncz_(BRAK_KOMPUTERA, ms);
  }
  bool wysylaj_(uint32_t ms) {
    for (int raz = 0; raz < 4; raz++) {
      if (poszlo_ == w_buf_) {
        if (!zostalo_) {
          stopka_ = hmac_.wynik();
          if (stan_ == DANE || stan_ == NAGLOWEK) memcpy(buf_.get(), (stopka_ + "\n").data(), w_buf_ = stopka_.size() + 1), poszlo_ = 0;
          zostalo_ = -1;
        } else if (zostalo_ < 0) {
          stan_ = POTWIERDZENIE;
          od_ = ms;
          return false;
        } else {
          stan_ = DANE;
          const int n = fread(buf_.get(), 1, std::min<long>(KAWALEK, zostalo_), f_);
          if (n <= 0) return zakoncz_(PRZERWANE, ms);
          hmac_.dodaj(buf_.get(), n);
          w_buf_ = n, poszlo_ = 0, zostalo_ -= n;
        }
      }
      const int n = s_.wyslij(buf_.get() + poszlo_, w_buf_ - poszlo_);
      if (n < 0) return zakoncz_(PRZERWANE, ms);
      if (n == 0) return ms - od_ > 10000 ? zakoncz_(PRZERWANE, ms) : false;
      poszlo_ += n;
      od_ = ms;
    }
    return false;
  }
  // "OK <podpis(kod, "mam" + stopka)>": dopiero wtedy plik uznany za wysłany
  bool potwierdz_(uint32_t ms) {
    std::string t;
    const int n = s_.czytaj(t);
    char p[65] = {};
    if (n > 0 && sscanf(t.c_str(), "OK %64s", p) == 1 && strlen(p) == 64) {
      if (!rowne(Podpis::razem(kod, "mam" + stopka_), p)) return zakoncz_(ZLY_KOD, ms);
      fclose(f_), f_ = nullptr;
      mkdir((katalog + "/wyslane").c_str(), 0775);
      const std::string cel = katalog + "/wyslane/" + plik_;
      remove(cel.c_str());
      if (rename((katalog + "/" + plik_).c_str(), cel.c_str()) != 0) return zakoncz_(PRZERWANE, ms);
      wyslane++, czeka--;
      return zakoncz_(OK, ms);
    }
    if (n < 0 || ms - od_ > 10000) return zakoncz_(PRZERWANE, ms);
    return false;
  }
};

}  // namespace gps
