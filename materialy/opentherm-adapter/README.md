# Adapter OpenTherm do rekuperatora (próba na Wemos D1 mini)

Schemat `opentherm-schemat.png`, nóżki i lista połączeń `opentherm-lutowanie.png`. Układ wg
https://github.com/agasy18/esp32-opentherm-perfboard, z zamiennikami: mostek = 4 × 1N4007, Z5 = 4V3 + 0V8 w szereg (0V8 odwrotnie), Z7 = 4V3,
R5 może mieć 1,2-4,7 kΩ. Jeszcze niesprawdzony na żywo.

Próba bez rekuperatora i Wemosa: 24 V przez dwa 2,2 kΩ równolegle na miejsca śrubek rekuperatora. VB+ do VB-: ok. 15-16 V,
a po podaniu 3,3 V na R4 (minus na nóżkę 2 w U1) ok. 5-6 V. Masy Wemosa nie łączyć z VB-.

Program: `firmware/czujniki/opentherm-proba-dom.yaml` + `opentherm_brink.h` (tylko odczyt, D5 nadaje, D6 odbiera; OLED Shield na D1 i D2 pokazuje kolejne wartości co 2 s),
test `narzedzia/test_opentherm.cpp`. Pierwszy krok na rekuperatorze: przycisk „Spis parametrów do dziennika”
i porównanie liczb z menu rekuperatora. HR Small nie jest jeszcze nigdzie potwierdzony.

**Uwaga przy montażu U1:** na schemacie U1 ma nóżki 4 i 3 po lewej, a 1 i 2 po prawej, w tej samej kolejności z góry na dół. Prawdziwy PC817 widziany z góry tak nie wygląda (to odbicie lustrzane). Przy układzie płytki jak na schemacie U1 trzeba wlutować od spodu albo skrzyżować przewody po jednej stronie. U2 wchodzi normalnie, kropką do strony rekuperatora.
