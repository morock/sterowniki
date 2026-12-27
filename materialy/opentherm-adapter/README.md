# Adapter OpenTherm do rekuperatora (próba na Wemos D1 mini)

Schemat `opentherm-schemat.png`, nóżki i lista połączeń `opentherm-lutowanie.png`. Układ wg
https://github.com/agasy18/esp32-opentherm-perfboard, z zamiennikami: D5 = 4V3 + 0V8 w szereg (0V8 odwrotnie), D7 = 4V3,
R5 może mieć 1,2-4,7 kΩ. Jeszcze niesprawdzony na żywo.

Próba bez rekuperatora i Wemosa: 24 V przez 1 kΩ (min. 0,5 W) na wejścia ~ mostka. VB+ do VB-: ok. 15-16 V,
a po podaniu 3,3 V na R4 (minus na nóżkę 2 w U1) ok. 5-6 V. Masy Wemosa nie łączyć z VB-.

Program: `firmware/czujniki/opentherm-proba-dom.yaml` + `opentherm_brink.h` (tylko odczyt, D1 nadaje, D2 odbiera),
test `narzedzia/test_opentherm.cpp`. Pierwszy krok na rekuperatorze: przycisk „Spis parametrów do dziennika”
i porównanie liczb z menu rekuperatora. HR Small nie jest jeszcze nigdzie potwierdzony.
