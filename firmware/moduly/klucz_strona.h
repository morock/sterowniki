// Treść strony /klucz (klucz_www.h), osobno, żeby dała się sprawdzić w przeglądarce bez modułu (narzedzia/test_klucz.cpp).
#pragma once
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>

namespace kolaj {

inline std::string klucz_strona(const char *klucz) {  // nullptr = ukryty
  std::string t = "<!DOCTYPE html><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Klucz</title>"
                  "<body style='font:18px sans-serif;max-width:32em;margin:2em auto;padding:0 1em'><h2>Klucz synchronizacji</h2>";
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
             "<p>Wklej go na stronie drugiego modułu w pole „Klucz synchronizacji” i naciśnij Enter. Bez Entera klucz się nie zapisze. To hasło: nie wysyłaj go nikomu.";
}

}  // namespace kolaj
