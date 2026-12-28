// Treść strony /klucz (klucz_www.h), osobno, żeby dała się sprawdzić w przeglądarce bez modułu (narzedzia/test_klucz.cpp).
#pragma once
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>

namespace kolaj {

// v0.84: klucz wklejony w formularzu; false = za krótki albo za długi (co najmniej 32 znaki bez spacji)
inline bool klucz_oczysc(const std::string &x, char *cel, size_t ile) {
  size_t n = 0;
  for (char c : x) {
    if ((uint8_t) c <= 32 || c == 127) continue;
    if (n + 1 >= ile) return false;
    cel[n++] = c;
  }
  cel[n] = 0;
  return n >= 32;
}

enum KluczWidok : uint8_t { KL_ZWYKLY, KL_FORMULARZ, KL_PRZYJETY, KL_ZLY };
inline std::string klucz_strona(const char *klucz, KluczWidok w = KL_ZWYKLY) {  // nullptr = ukryty
  std::string t = "<!DOCTYPE html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Klucz</title>"
                  "<body style='font:18px sans-serif;max-width:32em;margin:2em auto;padding:0 1em'><h2>Klucz synchronizacji</h2>";
  if (w == KL_PRZYJETY) {
    return t + "<p><b>Klucz zapisany.</b> Moduł może już sterować. Na jego ekranie w Ustawienia, Sieć i pogoda zamiast „brak” "
               "będzie przycisk „Pokaż klucz synchronizacji na stronie”.";
  }
  if (w == KL_FORMULARZ || w == KL_ZLY) {
    if (w == KL_ZLY) t += "<p><b>Nie zapisano.</b> Klucz ma mieć od 32 do 128 znaków. Skopiuj go jeszcze raz w całości.";
    return t + "<p>Ten moduł nie ma klucza. Wklej klucz skopiowany ze strony /klucz drugiego modułu."
               "<form method=post action=/klucz><input name=k type=password autocomplete=off autofocus style='width:100%;box-sizing:border-box;font:16px monospace;padding:.5em'>"
               "<p><button style='font-size:18px;padding:.5em 1em'>Zapisz klucz</button></form>";
  }
  if (!klucz) {
    return t + "<p>Klucz jest ukryty. Na ekranie tego modułu wybierz Ustawienia, Sieć i pogoda, „Pokaż klucz synchronizacji na stronie”, "
               "a potem w ciągu 2 minut odśwież tę stronę.";
  }
  t += "<input id=k readonly style='width:100%;box-sizing:border-box;font:16px monospace;padding:.5em' value='";
  for (const char *p = klucz; *p; p++) {  // znaki specjalne HTML jako kody
    const uint8_t c = *p;
    char z[8];
    snprintf(z, sizeof(z), "&#%u;", (unsigned) c);
    if (isalnum(c) || c > 127) t += *p;
    else t += z;
  }
  return t + "'><p><button style='font-size:18px;padding:.5em 1em' onclick=\"k.select();k.setSelectionRange(0,999);"
             "this.textContent=document.execCommand('copy')?'Skopiowano':'Zaznaczono, skopiuj ręcznie'\">Kopiuj</button>"
             "<p>W drugim module (od wersji 0.84) otwórz jego adres z dopiskiem /klucz, wklej i naciśnij „Zapisz klucz”. W starszym wklej w pole „Klucz synchronizacji” na jego stronie i naciśnij Enter. To hasło: nie wysyłaj go nikomu.";
}

}  // namespace kolaj
