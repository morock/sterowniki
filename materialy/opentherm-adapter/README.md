# Adapter OpenTherm do rekuperatora (próba na Wemos D1 mini)

Schemat `opentherm-schemat.png`, nóżki i lista połączeń `opentherm-lutowanie.png`. Układ wg
https://github.com/agasy18/esp32-opentherm-perfboard, z zamiennikami: mostek = 4 × 1N4007, Z5 = 4V3 + 0V8 w szereg (0V8 odwrotnie), Z7 = 4V3,
R5 może mieć 1,2-4,7 kΩ. Sprawdzony na żywo 28.12.2026 na HR Small.

Próba bez rekuperatora i Wemosa: 24 V przez dwa 2,2 kΩ równolegle na miejsca śrubek rekuperatora. VB+ do VB-: ok. 15-16 V,
a po podaniu 3,3 V na R4 (minus na nóżkę 2 w U1) ok. 5-6 V. Masy Wemosa nie łączyć z VB-.

Program: `firmware/czujniki/opentherm-proba-dom.yaml` + `opentherm_brink.h` (odczyt i od 0.3.0 wybór biegu, D5 nadaje, D6 odbiera; OLED Shield na D1 i D2 pokazuje kolejne wartości co 2 s),
test `narzedzia/test_opentherm.cpp`. Pierwszy krok na rekuperatorze: przycisk „Spis parametrów do dziennika”
i porównanie liczb z menu rekuperatora.

**Uwaga przy montażu U1:** na schemacie U1 ma nóżki 4 i 3 po lewej, a 1 i 2 po prawej, w tej samej kolejności z góry na dół. Prawdziwy PC817 widziany z góry tak nie wygląda (to odbicie lustrzane). Przy układzie płytki jak na schemacie U1 trzeba wlutować od spodu albo skrzyżować przewody po jednej stronie. U2 wchodzi normalnie, kropką do strony rekuperatora.

## Pierwszy odczyt HR Small (28.12.2026, program 0.2.0)

Odpowiada: ID 72 = 0, 74 = 5/0, 75 = 2.76 (OpenTherm 2.3), 77 = 0, 80 = 8,9 °C, 81 = 80,0, 82 = 23,1 °C, 83 = 80,0, 86 = 0, 88 = 73 (liczba TSP). Nie zna: 71, 73, 76, 78, 79, 84, 85, 87, 90, 91.
81 i 83 = 80,0 to najpewniej brak czujnika. W czasie spisu ani jednego błędu.

TSP po kolei: 0-9: 70 0 100 0 150 0 20 44 0 1; 10-19: 0 100 1 2 1 2 3 1 0 2; 20-29: 0 0 61 1 0 0 1 3 60 0; 30-39: 0 0 0 80 80 0 0 1 0 0; 40-49: 1 8 10 0 4 10 0 0 221 0;
50-59: 50 0 0 0 0 109 122 1 0 0; 60-68: same zera; 69-72: 180 180 180 1.

Znaczenie (do potwierdzenia z menu rekuperatora): 0/2/4 = U1-U3, czyli 70/100/150 m³/h; 6 i 7 = U4, U5 w połówkach stopnia (10 i 22 °C); 55 i 56 = temperatury + 100 (9 i 22 °C, zgodne z ID 80 i 82); 69-71 = 180 m³/h, największy wydatek.
Przepływ (60-63), ciśnienia (64-67) i wydajność (ID 77) były zerowe, bo wentylatory stały.

**Pułapka:** po wykryciu OpenTherm HR Small staje na 0, dopóki nie dostanie wydatku (WRITE-DATA ID 71, 0-100 %). Sam podgląd zatrzymuje wentylację. Program 0.3.0 po starcie zawsze zadaje bieg 1 i powtarza polecenie co 8 s;
biegi 39 / 56 / 83 % to 70 / 100 / 150 z 180 m³/h (przelicznik do potwierdzenia przepływem). Przełącznik ścienny na 2 i 3 ma pierwszeństwo. Nie sprawdzono jeszcze, co się dzieje po utracie Wemosa.

**Próba biegów 28.12 (0.3.0):** rekuperator przyjął polecenia 56 % i 83 % (WRITE-ACK), ale przez 2 x 90 s nic się nie zmieniło: przepływ 70 / 70, ID 77 = 31 %.
Czyli przyjęcie polecenia nie znaczy, że steruje. Bieg 1 też pewnie pochodzi z samego rekuperatora: 70 m³/h było już 8 s po starcie Wemosa, a wcześniej gniazdko odłączyło prąd.
Różnica wobec działającego projektu brink_openhab: tam stale czytany jest też stan (ID 70), u nas ta prośba jest wyłączona przełącznikiem. Do sprawdzenia: włączyć ją i powtórzyć bieg 2.

**Kod 3 (28.12, bieg 1):** ID 72 = 3 przy zgaszonej fladze usterki i filtra (ID 70), nawiew 69, wywiew 70 m³/h, ciśnienie 85-89 / 22 Pa. Instrukcja HR Small nie zna F3 (są F2, F5, F9, F10), a C3 = wentylator nawiewu
na stałym ciśnieniu (duży opór), C6 = to samo dla wywiewu. Najpewniej więc ID 72 podaje też komunikaty C; do potwierdzenia na wyświetlaczu. Od 0.4.1 kody 3 i 6 nie są alarmem, tylko dopiskiem „duży opór”.
Samo włączenie pytania o stan (ID 70) nic nie zmieniło w pracy na biegu 1.

**ESP32:** `rekuperacja-opentherm-dom.yaml`, adapter na GPIO22 (nadawanie, żółty) i GPIO21 (odbiór, pomarańczowy), obok przekaźników. Działa na HR Small od 28.12.2026. Luźny brązowy (GND) dawał tysiące zmian na sekundę na odbiorze i „Brak odpowiedzi”.

**Sterowanie działa (28.12, po odłączeniu sterownika ściennego):** z podłączonym sterownikiem rekuperator tylko potwierdzał polecenia, bez niego zmienia wydatek po ok. 10-20 s. Średnie z ostatnich 30 s, filtr na czerpni założony:

| Bieg (zadane) | ID 77 | Nawiew / wywiew m³/h | Ciśnienie nawiew / wywiew Pa |
|---|---|---|---|
| 1 (39 %) | 38 % | 69 / 86 | 90 / 64 |
| 2 (56 %) | 55 % | 81 / 123 | 188 / 149 |
| 3 (83 %) | 82 % | 132 / 183 (nawiew jeszcze rósł) | 354 / 249 |

Wywiew pokazuje przelicznik: 100 % to ok. 220 m³/h, a nie 180. Biegi 70 / 100 / 150 m³/h to więc ok. 32 / 45 / 68 %; poprawić po pomiarze bez filtra (żeby porównanie było przy tych samych %).
Nawiew nie dochodzi do zadanego przepływu (kod 3 na każdym biegu): duży opór od strony czerpni albo kanałów nawiewu.

**Bez filtra na czerpni (te same biegi):** nawiew 69 / 81 / 135 m³/h, ciśnienie nawiewu 98 / 185 / 334 Pa, wywiewu 70 / 152 / 256 Pa, kod 3 bez zmian. Filtr na czerpni nie dławi więc nawiewu.
Właściciel: kanały czerpni, wyrzutu i wywiewu są bardzo krótkie, a nawiewne długie i skomplikowane; dojdzie szósty kanał nawiewny. To pasuje do wysokiego ciśnienia nawiewu. Po dołożeniu kanału powtórzyć pomiar.

**Pełny test z czujnikami DHT22 w kanałach (28.12, przed czyszczeniem filtrów, nastawy 39/56/83 %, średnie z ostatniej minuty biegu):**

| | bieg 1 | bieg 2 | bieg 3 |
|---|---|---|---|
| nawiew / wywiew, m³/h | 69 / 86 | 81 / 123 | 143 / 183 |
| ciśnienie nawiew / wywiew, Pa | 93 / 66 | 186 / 147 | 358 / 283 |
| czerpnia → nawiew, °C | 2,6 → 23,8 | 2,6 → 23,9 | 2,9 → 24,0 |
| wyciąg → wyrzut, °C | 25,2 → 12,7 | 25,2 → 13,1 | 25,1 → 13,9 |
| wilgotność wyciąg / wyrzut, % | 54,5 / 95,7 | 54,6 / 95,8 | 54,3 / 93,9 |
| odzysk liczony z temperatury nawiewu, % | 94 | 94 | 95 |
| odzysk z uwzględnieniem przepływów, % | ok. 75 | ok. 62 | ok. 74 |

Odzysk z temperatury nawiewu jest zawyżony, gdy nawiew jest słabszy od wywiewu; trzeba go pomnożyć przez stosunek przepływów.

**Po przedmuchaniu filtrów i przepięciu na ESP32 (28.12, 0.4.2, te same 39/56/83 %):**

| | bieg 1 | bieg 2 | bieg 3 |
|---|---|---|---|
| nawiew / wywiew, m³/h | 86 / 86 | 123 / 123 | 183 / 183 |
| ciśnienie nawiew / wywiew, Pa | 201 / 68 | 329 / 147 | 303 / 253 |
| kod | 0 | 0 | 0 |
| czerpnia → nawiew, °C | 2,8 → 22,0 | 2,7 → 22,3 | 2,7 → 23,6 |
| odzysk (przepływy równe), % | ok. 87 | ok. 88 | ok. 93 |

Równe przepływy i kod 0 były już przed czyszczeniem, po wyłączeniu i włączeniu rekuperatora (bieg 1: 210 / 73 Pa). Przyczyna zmiany nieustalona. Na biegu 1 ciśnienie nawiewu po czyszczeniu waha się 185-201 Pa.
Instrukcja: 75 m³/h = 40 Pa, 100 = 80 Pa, 150 = 160 Pa. Nawiew ma więc na biegu 1 ok. 3 razy większy opór, niż powinien, wywiew jest w porządku.

**Gdzie jest opór nawiewu (28.12, bieg 1, 86 m³/h):** anemostaty nawiewne otwarte na maksimum: 210-217 Pa, bez poprawy. Zdjęty przewód nawiewny z króćca rekuperatora: 159 Pa.
Kanały w domu biorą więc ok. 50-55 Pa, zgodnie z instrukcją, a ok. 160 Pa zostaje w rekuperatorze albo od strony czerpni. Następne próby: bez filtra nawiewu, potem bez rury czerpni.
Odczyty odświeżają się po kolei, więc po zmianie biegu trzeba odczekać ok. 1,5 minuty.

**Próba filtrów (28.12, program 0.4.6, bieg 1 = 32 % = 70 m³/h, przewód nawiewny zdjęty z króćca, wywiew bez zmian):**

| Układ | Nawiew, Pa | Wywiew, Pa | Kod |
|---|---|---|---|
| wszystkie filtry na swoich miejscach | 78 | 20 | 3 |
| bez filtra w czerpni i bez filtra nawiewu | 0 | 14 | 0 |
| tylko filtr wstępny w czerpni | 0 | 13-14 | 0 |
| filtr w czerpni, filtry nawiewu i wywiewu w rekuperatorze zamienione miejscami | 16-17 | 36 | 0 |

Opór dawał filtr nawiewu w rekuperatorze (zabrudzony mimo przedmuchania albo źle osadzony), nie kanały, czerpnia ani wymiennik. Rekuperator nie pokazuje mniej niż 0 Pa.

Z założoną rurą (filtry dalej zamienione): 31 / 37 Pa, kod 0. Po godzinie wywiew nadal 37 Pa, więc suszenie nic nie dało: filtr jest raczej zapchany. Nawiew w tym czasie 31 -> 39 Pa.

## Zapis I1: próba nad- i podciśnienia (program 0.4.7)

I1 (stała nierównowaga, -100..+100 m³/h) to TSP 11, wartość + 100; odczytane 100 = 0 zgadza się z ustawieniem fabrycznym, tak samo I2-I7 w TSP 12-17. Zapis: WRITE-DATA ID 89 (jak w brink_openhab dla dużego Renovent HR; **w HR Small jeszcze niesprawdzony**).
I1 zostaje w rekuperatorze na stałe, także po zaniku prądu. Dlatego program zapisuje je tylko na próbę: bieg 3, najpierw 20 m³/h i odczyt, najwyżej 15 minut, potem samo wraca na 0 (także po usterce, zmianie biegu, utracie łączności i restarcie modułu).
Podciśnienia nie robić, gdy w tej samej części domu jest otwarte palenisko albo urządzenie gazowe z ciągiem kominowym.

## Pobór prądu (28.12, 0.4.9, stare filtry, filtry nawiewu i wywiewu zamienione)

Moc z miernika w Home Assistancie (platform homeassistant; encje są domyślnie `internal`, stąd `internal: false`), średnia z ustalonej części etapu:

| Bieg | Moc | Prąd | Nawiew / wywiew | Ciśnienie nawiew / wywiew | Wg instrukcji |
|---|---|---|---|---|---|
| 1 | 25,1 W | 0,172 A | 70 / 70 m³/h | 36 / 34 Pa | 24-26 W |
| 2 | 55,3 W | 0,373 A | 99 / 99 m³/h | 111 / 156 Pa | 30-42 W, 30-68 Pa |
| 3 | 127,0 W | 0,821 A | 150 / 147 m³/h | 233 / 322 Pa | 62-86 W, 60-150 Pa |

Na biegach 2 i 3 opór i moc są wyraźnie ponad zakresem z instrukcji; powtórzyć po założeniu nowych filtrów. Próby I1 i 100 % wydatku odłożone.

## Poniżej 70 m³/h (28.12, sterownik 0.6.1)
Zadane 18 % (40 m³/h): rekuperator zgłasza wydajność 22 % (odpowiada to 50 m³/h), ale przepływ, ciśnienia i pobór mocy zostają jak przy 32 %: 69/69 m³/h, 34/36 Pa, 24,5 W, kod 0. Przypuszczenie, niesprawdzone: dolną granicą jest nastawa U1 (tu 70; instrukcja pozwala na 50).
