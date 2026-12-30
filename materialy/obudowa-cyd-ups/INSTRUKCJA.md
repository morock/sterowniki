# CYD + UPS 2x18650 – wydruk i montaż

Projekt własny (OpenSCAD), bez części z cudzych modeli, na licencji tego repozytorium.

Moduł: UPS Type-C 15 W 3 A z koszykiem 2×18650, wersja 5 V, płytka 88,6 × 42,5 mm (AliExpress 1005007520617736). Obudowa: 95,8 × 63,8 mm z nóżkami, ok. 54 mm głębokości.

**Stan: ta wersja nie jest jeszcze sprawdzona na wydruku.** Wnęka na koszyk była powiększana po uwagach z przymiarek, a kolizje sprawdzono tylko w modelu.

Wszystkie wymiary modułu są na górze `cyd_ups.scad`. STL-e są w skali 1:1, slicer zostaje na 100%. Plik `cyd_obudowa.scad` jest potrzebny tylko do makiety płytki CYD w podglądzie.

## Zmierz przed drukiem komory
| Co | W modelu | Zmienna | Skąd |
|---|---|---|---|
| Płytka | 88,6 × 42,5 mm | `mod_dl`, `mod_sz` | potwierdzone, grafika sprzedawcy |
| Całość z ogniwami | 30 mm | `mod_wys` | zmierzone |
| Ogniwa/koszyk + płytka (bez kondensatorów) | 22,4 mm | `mod_tyl` | opis aukcji |
| Środek otworów przy USB-C: od krawędzi / od boku | 2,0 / 2,5 mm | `mod_otw_xu`, `mod_otw_y` | **szacunek ze zdjęcia** |
| Średnica otworów | 3,0 mm | `mod_otw_d` | **szacunek ze zdjęcia** |
| Wnęka na koszyk | od 1,4 mm od krawędzi UPS (minus) do 0,6 mm przed otworem śruby przy USB-C (plus), razem ok. 83,3 mm | `polka_ups`, `scianka_usb` | dopasowane po uwagach z przymiarek |
| Szerokość koszyka | 41 mm | `kosz_sz` | **szacunek ze zdjęcia** |
| USB-C na osi płytki / wystaje | 0 / 0,8 mm | `usbc_y`, `usbc_wyst` | **szacunek ze zdjęcia** |

Najpierw wydrukuj `wzornik` (kilka minut) i przyłóż do płytki: sprawdza obrys i otwory.

## Druk (PETG, bez podpór, tak jak leżą w STL)
przod, srodek, komora, klapka, popychacze; ogony 30/45/60 według potrzeb.

Wolne miejsce: 5 mm nad kondensatorami modułu, ok. 12,6 mm nad samą płytką (głośniczek, mała płytka). Zmienna `luz_el`.

## Śruby
11 × M3×10 (łeb do 6 mm): 4 ekran, 2 moduł (tylko od strony USB-C), 4 komora, 1 klapka. Do komory potrzebny śrubokręt o trzonku min. 40 mm i grubości do 6 mm.
Jeśli M3 nie przejdzie przez otwory modułu: M2,5×8–10 i `sruba_pilot` 2,1 w otworach modułu.

## Montaż
1. Przylutuj przewody do UPS+ i UPS− (strona elementów), zmierz napięcie: ma być ok. 5 V.
2. Włóż popychacze RST i BOOT od środka komory, główką do tyłu.
3. Włóż moduł: opuść go przesunięty ok. 0,6 mm w stronę USB-C, potem dosuń w stronę UPS, tak żeby krawędź płytki weszła pod dwa zaczepy. Przykręć 2 śrubami od strony USB-C.
4. Skręć przód, płytkę CYD i środek 4 śrubami.
5. Przeciągnij przewód przez okno w przegrodzie do P1 (VIN, GND); wtyczkę głośnika też teraz.
6. Złóż obie połowy, przykręć 4 śruby od tyłu.
7. Ogniwa wkładaj od tyłu, biegunowość według nadruku na płytce. Klapka: najpierw języczek, potem śruba.
8. Ogony (30°, 45° albo 60°) to jeden element na jednym kołku po stronie USB-C. Do wymiany ogniw zdejmij ogony.
