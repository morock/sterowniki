# Pomysły do zrobienia

Notatnik pomysłów. Nowe dopisuj na dole właściwej listy, z datą. Zrobione przenoś na koniec.

## Moduły z ekranem

### Wiadomości na ekranach modułów (23.12.2026, bez mikrofonów; zrobione w v0.31, do sprawdzenia)
- [x] Wiadomości na ekranie, np. „Kompilacja gotowa”, „Kliknij reset limitów”, „Kończy się węgiel”;
      na 4,3" także z dźwiękiem.
- [x] Odpowiedzi dotykiem: „OK”, „Później”, „Tak / Nie”. Sterowania kotłem i rekuperatorem tą drogą
      nie zatwierdzać.
- [x] Kliknięcie na jednym module ucisza i zamyka wiadomość na wszystkich pozostałych.
- [ ] Komunikacja z Claude (pytania i odpowiedzi) tylko na modułach przenośnych z baterią.
      Uśpiony moduł nie odbiera wiadomości: pokazać je po przebudzeniu.

### Obrót ekranu o 180 stopni na module 7" (23.12.2026)
- [ ] Przycisk „Obroc ekran” na 7" nic nie robił, bo przygotuj7.py wyłącza obrót (ekran RGB); w v0.31
      jest ukryty. Prawdziwy obrót (LVGL `rotation: 0`, set_rotation 180) sprawdzić na module
      w obu położeniach: liczy go procesor, więc mogą wrócić kreski naprawione w 7.02.
- [ ] 7": wolny wewnętrzny RAM spadł w 5 minut pracy najniżej do 7 kB (v0.30). Znaleźć, co go chwilowo zabiera.

### Do sprawdzenia: karta SD
- [ ] Pierwszy zapis po starcie daje errno 5 (PogPraca i Mobilna1, obie z baterią na IO23 = linia danych karty).
      v0.31 powtarza zapis od razu, ale przyczyna nie jest znana. W logu szukać „SD proba 1”.

## Rekuperator i bezpieczeństwo (23.12.2026)
- [x] Praca awaryjna rekuperatora: brak czujnika, godziny albo przekaźników (0.2.0, do sprawdzenia na płytce).
- [x] Strażnik modułów: ostrzeżenie, gdy kocioł, rekuperator albo akwarium zamilknie (v0.32, do sprawdzenia).
- [x] Kopia ustawień modułów bez ekranu: narzedzia/kopia_ustawien.py (do sprawdzenia na module).
      Moduły z ekranem mają kopię na karcie SD.
- [ ] Rekuperator reaguje na wilgoć i CO2 (np. SCD41).
- [ ] Nawiew tam, gdzie są ludzie: 16 serw, noc sypialnie, dzień salon.
- [ ] Podpowiedź wietrzenia z wilgotności bezwzględnej (piwnica).
- [ ] Prognoza węgla z uwzględnieniem mrozu.

## Dla domowników i nowych osób (23.12.2026)
- [ ] Tryb dla dzieci: duża godzina, pogoda, podpowiedź „weź czapkę”.
- [ ] Wspólna tablica: wiadomości domowe z telefonu na ekrany.
- [x] Demo na stronie: ekran modułu do poklikania w przeglądarce (demo.html, 23.12.2026).

## Małe płytki (bez ekranu lub z małym ekranem)
- [ ] Protokół modułów na ESP8266, ESP32 i ESP32-C3, żeby moduły z ekranem widziały ich czujniki.
- [ ] Program rekuperatora na ESP8266 do repozytorium (najpierw sprawdzić, czy nie ma w nim haseł).

## Strona i GitHub (planowane na czwartek 24.12.2026)
- [ ] Kreator doboru obudowy: płytka, ekran, bateria, głośnik, montaż; pliki STL do pobrania.
- [ ] Jedna nazwa projektu, krótsza lista aplikacji po scaleniu, opis i tagi repozytorium.

## Zrobione

### Bateria (v0.31, do sprawdzenia na modułach)
- [x] Dotknięcie kafelka z procentem (np. „69%”) otwiera **wykres baterii na całym ekranie**.
- [x] Dotknięcie kafelka z tekstem („laduje sie...”) otwiera **dane tekstowe i podsumowania**;
      w tym podmenu przyciski do **historii cykli**.
- [x] Krótsze komunikaty na ekranie głównym, bo „laduje sie, pelna za ok. ...” się nie mieści;
      np. „naladowanie za 42 min”.
- [x] Kolor paska baterii zależny od poziomu: 40–100% zielony, 20–40% żółty, niżej pomarańczowy
      i czerwony. Do sprawdzenia: płynne przejście zamiast skoków.

### Potwierdzanie ostrzeżeń (v0.30, do sprawdzenia na modułach), np. „Malo wegla” (23.12.2026)
Po „Rozumiem” na jednym module okno nie zawsze znika albo wraca na innych. Z kodu
(`ekrany.h` ostrzezenia(), `synchro.h` rozumiem_wyslij(), `kociol.h` malo_wegla()); nie sprawdzone na modułach:
- [x] „Rozumiem” idzie w sieć jeden raz, bez powtórki: kto nie odebrał, ostrzega dalej.
      Potwierdzenie powinno wracać w danych bieżących modułu, który ostrzega, aż do końca ostrzeżenia
      (zadziała też dla modułów włączonych później).
- [x] Potwierdzenie ginie, gdy ostrzeżenie zniknie choć na sekundę: wahanie na progu (okno nie ma
      zapasu 0,2 dnia, który ma wpis w dzienniku) albo 20 s bez danych od modułu.
- [x] Klucz to nazwa modułu, a nie rodzaj ostrzeżenia: po potwierdzeniu „Malo wegla” nie pokaże się okno
      „PIEC CHYBA ZGASL” z tego samego kotła. Potwierdzać osobno każdy rodzaj.

