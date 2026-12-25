# Nowości na małych modułach: jak z nich korzystać

Skrót jest na stronie Instrukcje, w dziale „Więcej możliwości” (`strona/instrukcje.json`, pole `wiecej`). Tu wersja robocza z szczegółami.

## Tryb awaryjny

Moduł ma w pamięci drugi, mały program. Włącza się sam, gdy główny nie działa, albo gdy o to poprosisz:
*Ustawienia → Tryb awaryjny*. Ustawienia i historia zostają.

**Co widać:** Powód (co się stało i co moduł zrobi dalej), Naprawa (jak wgrać program), Stan (pamięć, Wi-Fi, ustawienia)
i Testy (kolory, dotyk, dźwięk, dioda, RAM, pamięć programu, jasność).

**Co zrobić:**

1. Przeczytaj ekran **Powód**. Po braku prądu albo na prośbę moduł sam wróci do głównego programu.
2. Chcesz wrócić od razu? Naciśnij **Uruchom program główny** albo przycisk **BOOT** z tyłu płytki.
3. Program jest uszkodzony? Otwórz **Naprawa**, wpisz w przeglądarce podany adres, zaloguj się i wgraj plik `firmware.ota.bin`.
   Nie odłączaj zasilania, dopóki moduł sam się nie uruchomi.
4. Gdy strona się nie otwiera, zostaje kabel USB.

**Zwykła aktualizacja** też idzie przez ten tryb: najpierw włącz go, potem wgraj nowy program. Trwa to parę minut dłużej niż dawniej, za to
program główny ma 2,5 MB zamiast 1,75 MB.

Sterownik kotła nie ma tego trybu: przy złej wersji sam wraca do poprzedniej.

## Dom z daleka

Moduł zabrany z domu pokazuje przez internet z telefonu wybrane odczyty z Home Assistanta i ma kilka przycisków.
Przygotowanie krok po kroku: `narzedzia/ha/DOM-Z-DALEKA.md`. W skrócie:

1. Sprawdź, czy aplikacja Home Assistant działa w telefonie **bez Wi-Fi**. Jeśli nie, najpierw trzeba włączyć dostęp z internetu (https).
2. Zainstaluj integrację i wpisz, co moduł może zobaczyć.
3. W domu połącz moduł akcją „Połącz moduł”.
4. W podróży włącz hotspot 2,4 GHz, na module wybierz go w *Ustawienia → Sieć Wi-Fi* i otwórz *Menu → Dom z daleka*.

Zgubiony moduł odłączysz akcją „Odłącz moduł”.

## Bateria: pojemność i testy

Potrzebny jest miernik INA219 albo INA3221. Na płytkach, które mierzą samo napięcie, tych pomiarów nie ma.

- **Pojemność:** naładuj baterię do pełna, rozładuj poniżej 40 % i znów naładuj. Moduł sam policzy, ile ma mAh. Z każdym takim cyklem wynik jest pewniejszy.
- **Test baterii (1 minuta):** odłącz ładowarkę, otwórz *Bateria* i naciśnij przycisk. Ekran na chwilę zgaśnie. Nie dotykaj go, bo dotyk przerywa test.
  Wynik: ile godzin moduł podziała z ekranem, bez ekranu i bez Wi-Fi.
- **Ładowarka:** podłącz ją, a moduł sam zapisze jej prąd, napięcie i moc.
- **Historia cykli:** ostatnie ładowania i rozładowania, przetrwają restart i sen.

## Pakiet diagnostyczny

Gdy prosisz o pomoc: *Ustawienia → KARTA SD → Pakiet diagnostyczny → Zapisz*. Na karcie, w katalogu modułu, powstanie `pakiet.txt`
z wersją, pamięcią, startami, zasięgiem, baterią, ustawieniami i dziennikiem. Haseł i adresów w nim nie ma, a nazwy zastępuje `***`.
Mimo to przejrzyj plik przed wysłaniem. Moduł sam nigdzie go nie wysyła.

## Gdy coś nie działa

| Objaw | Co zrobić |
|---|---|
| Moduł wraca do trybu awaryjnego | wgraj program jeszcze raz; gdy to nie pomoże, zrób zdjęcie ekranów Powód i Stan |
| „Dom z daleka: za mało pamięci” | poczekaj chwilę, zamknij grę albo wykres i spróbuj ponownie |
| „Dom z daleka”: odmowa | adres jest nieaktualny, połącz moduł jeszcze raz w domu |
| Pojemność „jeszcze nieznana” | brakuje pełnego cyklu: do pełna, poniżej 40 %, do pełna |
| Nie widać hotspotu | ustaw w telefonie pasmo 2,4 GHz |
