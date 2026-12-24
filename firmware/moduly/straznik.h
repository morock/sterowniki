#pragma once
// =====================================================================
//  Strażnik modułów (v0.32): kto był w sieci i zamilkł
//
//  Każdy moduł ogłasza się co 5 s. Gdy przestanie na 20 minut, moduły z ekranem mówią o tym:
//  - z funkcją (kocioł, akwarium, rekuperacja): ostrzeżenie jak każde inne, z "Rozumiem",
//  - pozostałe (przenośne, z baterią): tylko szary wpis na liście modułów.
//  Liczy się wyłącznie cisza przy działającej własnej sieci: awaria routera nikogo nie oskarża.
//  Po dobie moduł znika z listy (widocznie został odłączony celowo).
//  Sama logika. Test: narzedzia/test_straznik.cpp
// =====================================================================
#include "jezyk.h"
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <string>

namespace kolaj {

static const uint32_t STRAZ_ZNANY_S = 600;     // tyle musiał być w sieci, żeby go pilnować
static const uint32_t STRAZ_CISZA_S = 1180;    // + 20 s, po których moduł przestaje być "obecny"
static const uint32_t STRAZ_KONIEC_S = 86400;

struct Obecnosc {
  uint32_t slyszany = 0, cisza = 0;  // sekundy
  time_t ostatnio = 0;               // 0 = moduł nie zna godziny

  // co sekundę; teraz = 0, gdy nie ma godziny
  void tick(bool obecny, bool siec, time_t teraz) {
    if (obecny) {
      if (slyszany < STRAZ_ZNANY_S) slyszany++;
      cisza = 0;
      ostatnio = teraz;
    } else if (siec && cisza < STRAZ_KONIEC_S) {
      cisza++;
    }
  }
  bool znany() const { return slyszany >= STRAZ_ZNANY_S && cisza && cisza < STRAZ_KONIEC_S; }
  bool milczy() const { return znany() && cisza >= STRAZ_CISZA_S; }
  // stały przez całą ciszę: "Rozumiem" potwierdza ostrzeżenie po treści
  std::string opis() const {
    if (!ostatnio) return TL("nie odpowiada");
    struct tm a;
    localtime_r(&ostatnio, &a);
    char t[32];
    snprintf(t, sizeof(t), TL("nie odpowiada od %02d:%02d"), a.tm_hour % 24, a.tm_min % 60);
    return t;
  }
};

}  // namespace kolaj
