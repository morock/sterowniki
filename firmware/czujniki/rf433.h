// =====================================================================
//  Radio 433 MHz: piloty i czujniki ze stałym kodem (RC-Switch: EV1527, PT2262 itp.)
//
//  Tani odbiornik cały czas podaje szum, dlatego kod liczy się dopiero, gdy przyjdzie dwa razy
//  pod rząd. Trzymany przycisk pilota to jedno zgłoszenie, następne po sekundzie ciszy.
//  Kody zmienne (bramy, samochody) nie są obsługiwane.
// =====================================================================
#pragma once
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <string>
#include <vector>
#include "esphome/components/remote_base/rc_switch_protocol.h"

namespace rf433 {

struct Kod {
  uint64_t kod = 0;
  uint8_t bity = 0, protokol = 0;
  bool operator==(const Kod &b) const { return kod == b.kod && bity == b.bity && protokol == b.protokol; }
};
inline std::string kod_txt(uint64_t k) {
  char t[24];
  snprintf(t, sizeof(t), "%llu", (unsigned long long) k);
  return t;
}

class Radio {
 public:
  static const int ILE = 5;                 // ostatnie kody na LCD
  struct Wpis { Kod k; time_t kiedy; };
  std::vector<Wpis> ostatnie;               // pierwszy = najnowszy
  uint32_t odebrane = 0;
  std::function<void(const Kod &)> nowy;

  // surowy odbiór z remote_receiver
  void odbior(const esphome::remote_base::RawTimings &x, uint32_t tolerancja, uint32_t ms, time_t teraz) {
    using namespace esphome::remote_base;
    if (x.size() < 24) return;
    for (uint8_t p = 1; p <= 8; p++) {
      RemoteReceiveData d(x, tolerancja, TOLERANCE_MODE_PERCENTAGE);
      Kod k;
      if (!rc_switch_protocol(p).decode(d, &k.kod, &k.bity) || k.bity < 12 || !k.kod) continue;
      k.protokol = p;
      ramka(k, ms, teraz);
      return;
    }
  }
  void ramka(const Kod &k, uint32_t ms, time_t teraz) {
    const bool powtorka = k == poprz_ && ms - poprz_ms_ < 500;
    poprz_ = k;
    poprz_ms_ = ms;
    if (!powtorka) return;
    const bool trzymany = k == zgl_ && zgl_ms_ && ms - zgl_ms_ < 1000;
    zgl_ = k;
    zgl_ms_ = ms | 1;
    if (trzymany) return;
    odebrane++;
    ostatnie.insert(ostatnie.begin(), Wpis{k, teraz});
    if (ostatnie.size() > ILE) ostatnie.pop_back();
    if (nowy) nowy(k);
  }
  // false = zły kod
  static bool sprawdz(const std::string &tekst, int protokol, int bity, Kod &k) {
    char *koniec = nullptr;
    k.kod = strtoull(tekst.c_str(), &koniec, 10);
    if (tekst.empty() || *koniec || !k.kod || protokol < 1 || protokol > 8 || bity < 8 || bity > 64) return false;
    if (bity < 64 && k.kod >> bity) return false;
    k.protokol = protokol;
    k.bity = bity;
    return true;
  }

 private:
  Kod poprz_, zgl_;
  uint32_t poprz_ms_ = 0, zgl_ms_ = 0;
};
inline Radio radio;

}  // namespace rf433
