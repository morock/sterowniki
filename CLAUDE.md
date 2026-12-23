# Dla Claude: zacznij tutaj

Projekt „Bociek”: domowe sterowniki i moduły na ESP32 / ESP8266 (ESPHome). Odpowiadaj po polsku.

1. Przeczytaj `materialy/projekt.md`: płytki, piny, programy, sieć, zasady, pułapki i stan prac.
2. Pomysły: `materialy/pomysly.md`. Historia prac: `materialy/dziennik-prac.md` (na koniec sesji dopisz wpis).
3. Dokładne piny i opis są w nagłówku pliku `.yaml` danej płytki. Gdy różnią się od zestawienia, wygrywa plik `.yaml`.

Najważniejsze:
- Repozytorium jest publiczne. Żadnych haseł, kluczy, imion domowników, PIN-ów ani kopii pamięci płytek.
- Wspólny program ekranów: `firmware/moduly`. Płytki bez ekranu: `firmware/czujniki`. Nie twórz osobnych programów.
- Nowa wersja najpierw na PogPraca i Mobilna1, na resztę zbiorczo.
- Push do `main` publikuje stronę i wersję testową, tag `v…` wersję stabilną. Tag stawiaj na osobnym commicie z samymi sprawdzonymi płytkami (wzór: opis tagu `v2026.12.23`). Pracuj na gałęzi wersji (np. `v0.32`).
- Gdy zmienia się płytka, pin, wersja albo wyjdzie nowa pułapka, popraw `materialy/projekt.md` w tym samym commicie.
