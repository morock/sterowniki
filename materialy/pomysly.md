# Pomysły do zrobienia

Notatnik pomysłów. Nowe dopisuj na dole właściwej listy, z datą. Zrobione przenoś na koniec.

## Moduły z ekranem

### Bateria (23.12.2026)
- [ ] Dotknięcie kafelka z procentem (np. „69%”) otwiera **wykres baterii na całym ekranie**.
- [ ] Dotknięcie kafelka z tekstem („laduje sie...”) otwiera **dane tekstowe i podsumowania**;
      w tym podmenu przyciski do **historii cykli**.
- [ ] Krótsze komunikaty na ekranie głównym, bo „laduje sie, pelna za ok. ...” się nie mieści;
      np. „naladowanie za 42 min”.
- [ ] Kolor paska baterii zależny od poziomu: 40–100% zielony, 20–40% żółty, niżej pomarańczowy
      i czerwony. Do sprawdzenia: płynne przejście zamiast skoków.

### Wiadomości na ekranach modułów (23.12.2026, bez mikrofonów)
- [ ] Wiadomości na ekranie, np. „Kompilacja gotowa”, „Kliknij reset limitów”, „Kończy się węgiel”;
      na 4,3" także z dźwiękiem.
- [ ] Odpowiedzi dotykiem: „OK”, „Później”, „Tak / Nie”. Sterowania kotłem i rekuperatorem tą drogą
      nie zatwierdzać.
- [ ] Kliknięcie na jednym module ucisza i zamyka wiadomość na wszystkich pozostałych.
- [ ] Komunikacja z Claude (pytania i odpowiedzi) tylko na modułach przenośnych z baterią.
      Uśpiony moduł nie odbiera wiadomości: pokazać je po przebudzeniu.

### Do poprawki: potwierdzanie ostrzeżeń, np. „Malo wegla” (23.12.2026)
Po „Rozumiem” na jednym module okno nie zawsze znika albo wraca na innych. Z kodu
(`ekrany.h` ostrzezenia(), `synchro.h` rozumiem_wyslij(), `kociol.h` malo_wegla()); nie sprawdzone na modułach:
- [ ] „Rozumiem” idzie w sieć jeden raz, bez powtórki: kto nie odebrał, ostrzega dalej.
      Potwierdzenie powinno wracać w danych bieżących modułu, który ostrzega, aż do końca ostrzeżenia
      (zadziała też dla modułów włączonych później).
- [ ] Potwierdzenie ginie, gdy ostrzeżenie zniknie choć na sekundę: wahanie na progu (okno nie ma
      zapasu 0,2 dnia, który ma wpis w dzienniku) albo 20 s bez danych od modułu.
- [ ] Klucz to nazwa modułu, a nie rodzaj ostrzeżenia: po potwierdzeniu „Malo wegla” nie pokaże się okno
      „PIEC CHYBA ZGASL” z tego samego kotła. Potwierdzać osobno każdy rodzaj.

## Małe płytki (bez ekranu lub z małym ekranem)
- [ ] Protokół modułów na ESP8266, ESP32 i ESP32-C3, żeby moduły z ekranem widziały ich czujniki.
- [ ] Program rekuperatora na ESP8266 do repozytorium (najpierw sprawdzić, czy nie ma w nim haseł).

## Do sprawdzenia
- [ ] Rekuperator (4 czujniki DHT): co jakiś czas kreski zamiast odczytu, pewnie błędy odczytu
      z wyciągu i chyba z wyrzutu (23.12.2026).

## Strona i GitHub (planowane na czwartek 24.12.2026)
- [ ] Kreator doboru obudowy: płytka, ekran, bateria, głośnik, montaż; pliki STL do pobrania.
- [ ] Jedna nazwa projektu, krótsza lista aplikacji po scaleniu, opis i tagi repozytorium.

## Zrobione
