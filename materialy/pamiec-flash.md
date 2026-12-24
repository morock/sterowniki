# Co zajmuje pamięć flash (24.12.2026, v0.47)

Pomiar z pliku `.map` i `.elf` gotowej kompilacji na 2,8". Miejsce na program: 1792 KB (1 835 008 B),
zajęte 1674 KB (93,4 %), wolne ok. 118 KB (6,6 %). Procenty od całości.

| Co | KB | % |
|---|---|---|
| Wi-Fi (sterownik, WPA) | 364 | 20,3 |
| Nasz program | 282 | 15,7 |
| LVGL (rysowanie ekranu) | 162 | 9,0 |
| System ESP-IDF | 149 | 8,3 |
| ESPHome (HA, panel www, aktualizacje) | 133 | 7,4 |
| Napisy i komunikaty (nasze ok. 33, ESPHome ok. 17, system ok. 76) | 126 | 7,0 |
| Sieć (TCP/IP, mDNS, serwer www) | 117 | 6,5 |
| Szyfrowanie | 96 | 5,4 |
| Biblioteki C/C++ | 78 | 4,4 |
| Czcionki (Montserrat 12/14/16/20: 61, duże cyfry: 13) | 74 | 4,1 |
| Karta SD | 42 | 2,3 |
| Angielski (sama tabela) | 33 | 1,8 |
| Drobne luki | ok. 19 | 1,1 |

Nasz program: ustawienia, menu i wspólna logika ok. 148, ekrany 40, kocioł 31, historia + dziennik + raport 14, gry z rankingiem 13,
sieć modułów i kopia ustawień 12, bateria 7, domownicy 7, rekuperacja 5, motywy ok. 3, akwarium 1, Webasto 1.
Podział jest przybliżony: funkcje wspólne trafiają do „wspólnej logiki”, a napisy podzielone są po tym, w czyich plikach występują.

## Wolne miejsce na innych ekranach (v0.47)

3,5" rezystancyjny ok. 88 KB, A16 ok. 585 KB, 4,3" ok. 5,6 MB, 3,5" pojemnościowy ok. 5,7 MB, 7" ok. 5,9 MB.
Ciasno jest tylko na 2,8" i 3,5" rezystancyjnym. Angielski kosztował tam razem ok. 41 KB (tabela + obsługa).

## Skąd wziąć miejsce, gdy zabraknie (nic z tego nie zrobione)

1. **Komunikaty systemu (ok. 76 KB, zysk na pewno mniejszy):** najlepszy kandydat, nie znika żadna funkcja; log powie mniej przy awarii.
   Właściciel (24.12): na razie nie. Zysk pokaże dopiero próbna kompilacja.
2. **Angielski w osobnej wersji programu:** ok. 40 KB.
3. **Wersja bez karty SD:** do ok. 42 KB.
4. **Jeden rozmiar czcionki mniej:** 11–21 KB.
5. Usuwanie motywów, gier, akwarium albo Webasto prawie nic nie daje.

## Chiński

Szacunek: czcionka i tabela ok. 55–65 KB (oszczędnie), 130–150 KB (ładniej). Propozycja: najpierw tylko 7", 4,3" i 3,5" pojemnościowy.
Na małych polski i angielski, a chiński dopiero gdy ktoś poprosi: osobna wersja polski + chiński zamiast angielskiego (ok. 15–25 KB więcej niż teraz).
Najpierw trzeba obejrzeć angielski na module. Decyzji właściciela jeszcze nie ma.
