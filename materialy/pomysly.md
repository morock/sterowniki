# Pomysły do zrobienia

Notatnik pomysłów. Nowe dopisuj na dole właściwej listy, z datą. Zrobione przenoś na koniec.

## Kolejność (28.12.2026, zatwierdzona przez użytkownika)
1. Moduły 0.82 (pytanie przed aktualizacją) razem z programem awaryjnym 1.6 (pasek zasięgu i baterii).
2. Rekuperator: podpowiedź „czas wyczyścić filtr” i bieg według CO2.
3. W wolnej chwili: T-Display 1,14" (wykres baterii i nauka pojemności, pilot, połączenie z Miernikiem) oraz moduły z ekranem:
   układanie i nazywanie kafelków, raport z pracy czujników. **Zrobione w 0.83 (na płytce niesprawdzone).**

**Przy następnym wgraniu na kocioł (prośba użytkownika, 28.12.2026):** pojemność zasobnika 250 kg i klawisze 25 / 50 / 100 kg / Do pełna (w kodzie od 0.84).
Domyślna wartość działa tylko, gdy moduł nie ma zapisanej własnej: po wgraniu sprawdzić „Pojemność zasobnika” i w razie potrzeby ustawić 250.

Program awaryjny: ekrany „Sieć” i „Bateria”, WPS, wpisywanie hasła i własna sieć modułu sprawdzone przez użytkownika (28.12.2026).

## Uniwersalny licznik (28.12.2026, pomysł użytkownika; napisany w 0.84, na płytce niesprawdzony)
Jeden licznik do Webasto, kotła, generatora, pojazdu i liczników domowych, ustawiany na ekranie. Opis działania: `projekt.md`. Niżej koncepcja.
Nie zrobione: liczenie zwłoki wtryskiwacza z dwóch tras (wpisuje się ją ręcznie), dane licznika przez sieć modułów.
- Trzy sposoby liczenia: impulsy (x ilość na impuls), czas otwarcia (x wydatek, np. wtryskiwacz, podajnik, palnik), częstotliwość (obroty, prędkość).
- Jednostki: g, kg, ml, l, m3, mm, m, km, kWh, sztuki, godziny. Kalibracja: odmierz, wpisz prawdziwą ilość, moduł sam wyliczy przelicznik.
- Wynik: razem, od wyzerowania, dziś, 7 i 30 dni, chwilowo, koszt, reszta w zbiorniku. Z trasą z GPS także l/100 km.
- Złącze P3 (2,8"): GND, IO35, IO22, IO21. Nie ma tam 3,3 V (jest na CN1). IO35 to tylko wejście, bez wewnętrznego podciągania, najwyżej 3,3 V: potrzebny rezystor ok. 10 k do 3,3 V, a sygnał 12/24 V przez transoptor.
- Nie dla zwykłej 2,8" ze strony (brak miejsca). W głębokim śnie licznik nie liczy. IO35 może już być zajęty jako wejście kotła (`wejscia.h`): ustawienia mają się wykluczać.
- Obliczenia kotła na węgiel zostają bez zmian; licznik działa obok.

**Koncepcja po rozmowie z użytkownikiem (28.12.2026):** trzy niezależne wybory, a profil tylko wypełnia je z góry.
1. *Skąd sygnał:* IO35 wprost (szybkie, także wtrysk) albo ekspander P00-P17 (wolne). Ekspander czytany jest co 13 ms (`wejscia.h`), więc tylko sygnały trwające co najmniej ok. 40 ms, do ok. 10 na sekundę; granicę zmierzyć. Pompka Webasto bywa na granicy, wtrysk odpada. Dalej: czujnik z sieci / HA, klawisz „+1”.
2. *Jak liczyć:* ilość na impuls; czas x wydatek; czas minus zwłoka x wydatek x liczba wtryskiwaczy; częstotliwość (obroty, prędkość).
3. *Kalibracja:* wartość z tabliczki; próba z miarką lub wagą (g <-> ml przez gęstość); od tankowania do tankowania; znana odległość albo GPS. Nowy przelicznik zawsze do zatwierdzenia, z powrotem do poprzedniego.
- Wtrysk: krótkie impulsy zawyżają wynik, dlatego osobno zwłoka otwarcia. Jedno tankowanie poprawia tylko wydatek; zwłokę można wyliczyć dopiero z dwóch różnych tras. Dotyczy wtrysku do kolektora; wtrysk bezpośredni i stary diesel nie. LPG: wtryskiwacze gazowe, własny przelicznik.
- Etapy: (1) silnik licznika, oba źródła sygnału, impulsy i czas, kalibracja miarką, profile proste; (2) kafelek, wykres, koszt, zbiornik, kalibracja z tankowań; (3) wtrysk, obroty, l/100 km z GPS; (4) drugi licznik naraz, dane z sieci.

## Propozycja na wersję po 0.83: łączenie modułów bez przeglądarki (28.12.2026, czeka na decyzję)
Wklejanie klucza synchronizacji ze strony sprawia kłopot (28.12.2026: 7" steruje, Mobilna1 nadal nie). Zamiast tego „Połącz moduły” na obu ekranach:
moduły uzgadniają w sieci jednorazowy klucz, oba pokazują tę samą liczbę z 6 cyfr, a użytkownik potwierdza ją na module, który ma klucz synchronizacji.
Dopiero wtedy klucz idzie zaszyfrowany. Bez zgody na ekranie nic nie wychodzi. Przed pisaniem sprawdzić miejsce (zwykła 2,8" ma ok. 200 B, więc bez niej).

## Moduły z ekranem

### Plan na 0.82: pytanie przed aktualizacją (28.12.2026, użytkownik chce; napisane, na płytce niesprawdzone)
- Po dotknięciu „Sprawdź aktualizację” moduł ma zostać na „Jest wersja X. Aktualizować?” i czekać na odpowiedź.
- Teraz przy włączonym „Aktualizuj automatycznie” zaraz po znalezieniu wersji zaczyna wgrywać (`nowosci.h`, `tick`: warunek `autom()` nie odróżnia sprawdzenia z ręki od własnego).
- Propozycja: klawisze „Aktualizuj” i „Później”. Bez odpowiedzi automat wraca do pracy dopiero po dłuższej chwili bez dotykania ekranu.

### Wiadomości na ekranach modułów (23.12.2026, bez mikrofonów; zrobione w v0.31, do sprawdzenia)
- [x] Wiadomości na ekranie, np. „Kompilacja gotowa”, „Kliknij reset limitów”, „Kończy się węgiel”;
      na 4,3" także z dźwiękiem.
- [x] Odpowiedzi dotykiem: „OK”, „Później”, „Tak / Nie”. Sterowania kotłem i rekuperatorem tą drogą
      nie zatwierdzać.
- [x] Kliknięcie na jednym module ucisza i zamyka wiadomość na wszystkich pozostałych.
- [ ] Komunikacja z Claude (pytania i odpowiedzi) tylko na modułach przenośnych z baterią.
      Uśpiony moduł nie odbiera wiadomości: pokazać je po przebudzeniu.

### Obrót ekranu o 180 stopni na module 7" (23.12.2026)
- [x] (v0.39 / 7.03, czeka na próbę na module) Przycisk „Obroc ekran” na 7" nic nie robił, bo przygotuj7.py wyłącza obrót (ekran RGB); w v0.31
      jest ukryty. Prawdziwy obrót (LVGL `rotation: 0`, set_rotation 180) sprawdzić na module
      w obu położeniach: liczy go procesor, więc mogą wrócić kreski naprawione w 7.02.
- [ ] 7": wolny wewnętrzny RAM spadł w 5 minut pracy najniżej do 7 kB (v0.30). Znaleźć, co go chwilowo zabiera.

### Piloty 433 MHz na KC868-A16 (23.12.2026, zrobione w 0.6.0, do sprawdzenia na płytce)
Skanowanie, nazwy, przypisanie czynności, dziennik i nadawanie: `piloty.h`, `rf433.h`, `kc868a16_rf.yaml`, test `narzedzia/test_piloty.cpp`.
- [ ] Próba na różnych pilotach: które kody odbiera, z jakiej odległości, czy szum nie daje fałszywych kodów.
- [ ] Na LCD: dopisanie pilota, nazwa, czynność (wyjście, wietrzenie, encja Home Assistanta), usunięcie, lista po restarcie.
- [ ] Dziennik po restarcie znika (historia zostaje w Home Assistancie). Czy zapisywać go w module?
Kody stałe da się podsłuchać, więc nie do bram, zamków ani ogrzewania.

### Ochrona baterii na 3,5" JC3248W535 (23.12.2026, do realizacji)
- [x] (napisane 23.12, czeka na próbę na płytce) Jak na CYD 2,8" (`bat_sen`): od ok. 3,4 V ekran gaśnie po minucie, przy ok. 3,2 V zapis danych i głęboki sen.
      Ta płytka mierzy samo napięcie (IO5, tryb adc), więc `sen_start` / `sen_sprawdz` w bateria.h potrzebują wersji
      dla ESP32-S3: inne piny, budzenie dotykiem (IO3, sprawdzić na module) i odczyt ADC zaraz po starcie.
      Bateria naładowana do końca: 4,14 V (zmierzył właściciel). Sprawdzić też, przy ilu woltach odcina sama płytka.
- [ ] 4,3": najpierw ustalić układ ładowania i pomiar baterii.

### Oszczędzanie baterii (24.12.2026, zrobione w v0.46, do sprawdzenia na modułach)
- [ ] Próba na PogPraca, Mobilna1 i Turkusie: czasy, dotyk, budzik, ładowarka, ostrzeżenie przy zgaszonym ekranie i oszczędnym Wi-Fi.
- [ ] Odczytać średni pobór (Ustawienia -> Oszczedzanie -> Pobor pradu) i zdecydować, czy warto też zwalniać procesor.
- [ ] 3,5" rezystancyjny i 4,3" nie mierzą baterii: można ustawić „Bateria w module: jest”, ale ładowarki nie zobaczą. 4,3" i 7" nie umieją zasypiać.

### Panel ze statystykami (24.12.2026, użytkownik pyta: ile osób pobrało jakie oprogramowanie, ile urządzeń pracuje i z jaką wersją)
- [ ] Najpierw pobrania z wydań GitHub, z podziałem na wersje i płytki (GitHub liczy je sam; pobrań z GitHub Pages nie liczy).
- [ ] Zgłaszanie się modułów razem z portalem: raz dziennie losowy numer, typ płytki i wersja, bez danych osobowych, tylko za zgodą właściciela. Potrzebny mały serwer.
- [ ] Gdzie postawić portal: (a) strona na GitHub Pages, a logowanie i dane w darmowej usłudze (Cloudflare Workers z D1, Supabase, Firebase; limity sprawdzić przed wyborem)
      albo (b) własny mały serwer włączony całą dobę: przez tunel, bez otwartego portu, oddzielony od sieci domowej, z kopiami i aktualizacjami.
      Wstępnie (b): komputer SERV, który i tak działa całą dobę, w osobnym kontenerze albo maszynie wirtualnej. Nie na urządzeniu z Home Assistantem.
- [ ] Przed portalem, na spokojnie: porządki w sieci domowej, np. osobna sieć dla komputera z portalem, bez drogi do modułów i Home Assistanta.

### Radio sterowane z innych modułów (24.12.2026, użytkownik chce: następne po trybie awaryjnym 1.1)
Radio gra na 4,3" (ma osobny układ dźwięku), a każdy moduł z ekranem może być do niego pilotem.
25.12 właściciel chce radio także na 7" (S3, 8 MB PSRAM). Najpierw: czy płytka ma złącze głośnika i jakie piny I2S (możliwy konflikt z czujnikami
IO17 / IO18), potem próba samego dźwięku. Ryzyko: mało szybkiej pamięci (dołek 14 kB) i paski na ekranie, bo obraz ciągle czyta PSRAM.
Zdjęcie sprzedawcy (25.12): jest złącze P6 "Speak" (2 styki) i układ U4 (8 nóżek, wygląda na NS4168, I2S). Piny (potwierdzone 25.12): BCLK IO0 (tak podaje
użytkownik forum HA), LRCLK IO18, DOUT IO17. Skutek: czujniki DHT / DS18B20 z IO17 / IO18 i przycisk BOOT nie działają razem z radiem; wolnych pinów płytka
nie ma, zostaje I2C (IO19 / IO20) albo złącze SPI (IO10-IO13), jeśli nie ma karty SD. Kod radia: `plytki/43/radio43.h`, dźwięk jak w `plytki/35/panel35.yaml`.
Od 7.04 radio jest na stałe w zwykłej wersji 7" (decyzja użytkownika, 25.12). W próbie podczas grania minimum szybkiej pamięci spadało do 3 kB; 7.04 przenosi do PSRAM zadanie tytułów (16 kB), serwer plików i mDNS.
Bateria do 7": brak złącza i ładowania na płytce, więc jak na 2,8" (ładowarka z przetwornicą 5 V); przy radiu INA219 tylko na I2C z dotykiem (IO19 / IO20), do dopisania.
Obudowa do 7": jest gotowa light-s7 (ramka i plecy) i uchwyt ścienny `light-sciana_s7.stl`; otwór na wtyczkę P6 sprawdzony na zdjęciu płytki, wydruku jeszcze nie było.
Po wgraniu próby radia (stacjonarka, 25.12): wolny RAM 32 kB, minimum 7 kB (przed: 66 / 10 kB), bez restartów; radio gra i obraz jest czysty (użytkownik, 25.12); do sprawdzenia dłuższe granie i pamięć.
- [ ] Pilot na Mobilna1 (v0.54, `pilot.h`): napisany, steruje przez Home Assistanta, więc 4,3" / 3,5" zostają bez zmian. Do sprawdzenia na module.
- [ ] Najpierw w pełni sprawne radio na 4,3": stabilna praca przez wiele godzin, stacje, MP3 z karty, głośność, budzik z radiem.
- [ ] Pilot na innych modułach przez sieć modułów (`synchro.h`): graj / stop, stacja, głośność, co teraz gra.
      7" jako duży pilot z listą stacji. Głośnika i pinów na nim nie trzeba.
- [ ] Gdy grających modułów jest kilka: wybór, na którym ma grać.
- [ ] Osobna próba, czy 7" może grać sam. Ryzyko: mało wewnętrznego RAM, ekran RGB czyta obraz z PSRAM (kreski, przycinanie dźwięku),
      a wzmacniacz prawdopodobnie używa IO17 / IO18, czyli pinów czujników (do potwierdzenia na płytce).

### Moduły mówią sobie o nowej wersji (26.12.2026, użytkownik chce: przełożone na v0.66)
- Zrobione w v0.66, na płytce niesprawdzone.
- [x] „Sprawdz aktualizacje” także w Ustawienia -> Sieć i pogoda; zrobione w kodzie, na płytce niesprawdzone.
- [x] Przełącznik do zaznaczenia w Ustawienia -> Sieć i pogoda. Bez zaznaczenia moduł działa jak dotąd (sprawdza po starcie i co 6 h).
- [x] Moduł, który znajdzie na stronie nowszą wersję, mówi o tym pozostałym w domowej sieci modułów (UDP 45028); one od razu same sprawdzają stronę.
      Wiadomość znaczy tylko „sprawdź stronę”: bez adresu i pliku, z limitem, jak często moduł na nią reaguje. Program dalej tylko ze strony, z sumą kontrolną.
- [x] Uwaga: wersja publiczna nie ma wspólnego klucza sieci modułów, więc trzeba rozstrzygnąć, jak przyjmie taką wiadomość.
- Pilnowanie GitHuba przez SERV albo Home Assistanta: na razie nie (użytkownik wybrał tylko pierwszą opcję).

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
- [x] (v0.39, czeka na próbę; Domownicy → serwis) Tryb dla dzieci: duża godzina, pogoda, podpowiedź „weź czapkę”.
- [ ] Wspólna tablica: wiadomości domowe z telefonu na ekrany.
- [x] Demo na stronie: ekran modułu do poklikania w przeglądarce (demo.html, 23.12.2026).

## Do zrobienia później (życzenia z 23.12.2026)
- [x] (0.4.0, czeka na próbę) Menu serwisowe na KC868-A16: przytrzymanie ŚRODKA przez 5 s. Trafiają tam tryb pracy, przypisanie wejść,
      gramy na impuls, odwrócenie sygnałów, widoczność w sieci, kalibracja i restart. W zwykłych opcjach zostają
      harmonogram, wietrzenie, boost, stan węgla i zakres akwarium.
      Dwa przyciski naraz odpadają: płytka widzi tylko ten o niższym napięciu.
- [ ] To samo menu serwisowe we wszystkich modułach (na ekranach dotykowych: przytrzymanie).
- [x] (v0.32; przyciski z HA sprawdzone na PogPraca 23.12.2026) Panele domowników za PIN-em: wybór użytkownika, osoba, klawiatura, 4 cyfry, własny panel z przyciskami
      z Home Assistanta (np. wyłączanie urządzeń, zmiany w harmonogramie). Imiona i PIN-y tylko w ustawieniach
      modułu, nigdy w repo. PIN w module chroni przed domownikami i gośćmi, nie zastępuje zabezpieczeń Home Assistanta.

## Plan na 0.69 (życzenie z 26.12.2026)
- [ ] Moduły domowe aktualizują się także poza domem: ten sam program co wersja przenośna (28p), plik ze strony bez haseł.
      Wi-Fi, klucz sieci modułów, klucz API i nazwa w pamięci modułu, miejsce na klucz w ustawieniach.
      Aktualizację dalej włącza użytkownik. Wymaga podziału z programem awaryjnym (raz kablem).
      Kolejność: PogPraca, po sprawdzeniu pozostałe 2,8". Bez kotła. Przed przejściem sprawdzić na próbie,
      czy ustawienia, wyniki gier i encje w Home Assistancie zostają.

## Do przemyślenia (23.12.2026)
- [ ] Alarm czadu i zalania na wszystkich ekranach: czujka ze stykiem alarmowym na wejściu dowolnej płytki.
      Atestowana czujka czadu zostaje, moduły tylko powtarzają jej alarm.
- [ ] Ochrona przed mrozem: ostrzeżenie, gdy w piwnicy albo przy rurach robi się blisko 0°.
- [x] (napisane 23.12 w v0.32, czeka na próbę) Raport dnia rano na ekranie, np. „W nocy 2,9 kg węgla, na dworze -6°, dosyp do piątku”.
- [x] (v0.39, czeka na próbę) Przypomnienia domowe: śmieci, filtry rekuperatora, popiół, przegląd komina.
- [ ] Dzwonek do drzwi: przycisk i na wszystkich ekranach „Ktoś dzwoni”.
- [x] (v0.39, na ekranie Spalanie) Koszt ogrzewania w złotych i porównanie z zeszłym tygodniem przy podobnej pogodzie.
- [ ] Podpowiedź wymiany filtrów z godzin pracy i biegów rekuperatora.
- [x] (v0.35-0.37, w próbach) Wspólna tabela wyników z gier ze wszystkich modułów.

## Małe płytki (bez ekranu lub z małym ekranem)

### KC868-A6 jedynym sterownikiem rekuperatora (27.12.2026, użytkownik zdecydował)
- Stary sterownik ścienny znika, zostaje tylko A6. Przed demontażem zdjęcie jego wnętrza (zworka J3, podpisy gniazda).
- Kolejność: próba biegów na sucho, podłączenie, sprawdzenie biegów, odłączenie dotychczasowego sterowania, dopiero potem A6 widoczne na ekranach.

### KC868-A6: więcej ekranów na OLED i testy z klawisza (27.12.2026, zrobione w 0.2.4, do sprawdzenia na płytce)
- Krótkie naciśnięcie klawisza na płytce: następny ekran (rekuperator, czujniki, wejścia, przekaźniki, serwa, sieć, testy).
- Długie przyciśnięcie na ekranie testu uruchamia test: przekaźniki po kolei albo serwo tam i z powrotem; naciśnięcie przerywa.
- Test przekaźników ma blokadę: po podłączeniu rekuperatora nie rusza biegów (1-3) ani zasilania (6), tylko wolne 4 i 5.
- Test serwa tylko w zapisanych granicach ruchu.

### T-Display 1,14": bateria wraca do wspólnego programu (23.12.2026)
Napisane w 0.4.0 (`akumulator.*`, `pilot.*`) i skompilowane, na płytce jeszcze niesprawdzone. Bez trybu Miernik.
Kod jest w `firmware/esphome-miernik` (`bateria.h`, ekrany Bateria i Nauka). W `bociek-czujniki-tdisplay.yaml`
została tylko linijka z napięciem i procentem.
- [ ] Ekran Bateria: wykres 6 / 24 / 48 h, procent, napięcie, „na ile wystarczy”, rozpoznanie ładowarki.
- [ ] Nauka pojemności, test baterii i kalibracja miernikiem; ochrona pustego ogniwa.
- [ ] Uśpienie z pomiarem co 5 min (wykres nie znika). Tylko na baterii i z wyłącznikiem: śpiący moduł nie odbiera
      ostrzeżeń ani wiadomości i nie steruje przekaźnikami.
- [ ] Pilot kieszonkowy: własna lista przycisków z Home Assistanta (jak w panelach domowników), prawy przycisk wybiera, lewy wykonuje.
- [ ] Podgląd domu: węgiel i kocioł, bieg rekuperatora, akwarium. Stan baterii innych modułów trzeba najpierw dodać do sieci modułów.
- [ ] Po wybudzeniu pokazać wiadomości i ostrzeżenia, które przyszły w czasie snu.
- [ ] Potem jeden program zamiast dwóch: Miernik Wi-Fi jako tryb pracy. Pobrać też zmiany z gałęzi `miernik-006`.

- [x] (0.3.0, siec.h) Protokół modułów na ESP8266, ESP32 i ESP32-C3, żeby moduły z ekranem widziały ich czujniki. Do sprawdzenia na każdej płytce.
- [ ] Program rekuperatora na ESP8266 do repozytorium (najpierw sprawdzić, czy nie ma w nim haseł).

## Strona i GitHub (planowane na czwartek 24.12.2026)
- [ ] Obudowa do druku na 3,5" ESP32-3248S035R (dotyk rezystancyjny). Potrzebne od właściciela: zdjęcia z tyłu i boków z linijką,
      wymiary z suwmiarki (długość, szerokość, grubość, rozstaw otworów), biurko czy ściana, bateria i głośnik.
      Wzór: jego biała obudowa na 4,3" (zdjęcia z 21.12.2026: tył na 4 śruby, szczeliny, otwór do zawieszenia).
### Zasady obudów do druku 3D (23.12.2026)
Zawieszka na ścianę jako krzyżyk (wieszanie w każdej pozycji), osłona zawieszki też krzyżyk, druk pleckami w dół bez podpór.

- [ ] Kreator doboru obudowy: płytka, ekran, bateria, głośnik, montaż; pliki STL do pobrania.
- [ ] Jedna nazwa projektu, krótsza lista aplikacji po scaleniu, opis i tagi repozytorium.
- [ ] Przemyśleć całe Menu na modułach z ekranem (24.12.2026). W 0.42 zostały cztery klawisze i wybór ekranu głównego; dalej do ustalenia:
      układ grup w Ustawieniach (jest ich ok. 20) i czy „Ustaw funkcje” nie powinno być jedną z nich.
- [ ] Panel użytkownika: lista modułów, wersje programów, zarządzanie (24.12.2026). Etapy: 1) lista modułów z wersją, sygnałem i ostatnim
      restartem w sieci domowej (dane są już w sieci modułów), 2) aktualizacja i kopia ustawień z tej listy, 3) dopiero potem konta i dostęp
      spoza domu - osobny projekt, bo wymaga serwera, logowania i zabezpieczeń.
- [ ] (możliwa przyczyna i poprawka w 0.43, czeka na próbę) OTA na 0.41 się zrywa.
- [ ] Promocja i społeczność: Facebook, YouTube, rolki, artykuły, Discord, GitHub Discussions (osobny wątek, gałąź `marketing`).

## Guan Lab: rozwiązania na miarę w tym samym programie (24.12.2026, na przyszłość)
Kierunek z gałęzi `marketing` (`materialy/marketing/`): Bociek zostaje darmowy i otwarty (GPL), Guan Lab 鹳 to marka. Na razie bez firmy i płatnych zleceń,
najpierw użytkownicy. Zasada: żadnych osobnych programów na klienta, tylko plik ustawień i nowa rola w programie wspólnym. Kolejność według pożytku także w domu:
- [x] (v0.51, na SD; bez wykresów, czeka na próbę) **Pakiet diagnostyczny:** jeden przycisk zapisuje na SD albo stronę modułu wersję, płytkę, czas pracy, przyczyny restartów, RAM, Wi-Fi, dziennik
      i wykresy, **bez haseł, kluczy, imion i nazw sieci**. Użytkownik sam go wysyła. Od 0.43 dziennik przetrwa restart, więc podstawa jest.
- [ ] **Rejestrator:** rola „tylko zapis”: wybrane czujniki i wejścia, własny odstęp, CSV na SD, wykres, alarm progu. Większość już jest (historia, SD, wejścia).
- [x] **Angielski na ekranie** (v0.47): Ustawienia, Ekran, „Jezyk / Language”. Opis w `projekt.md`.
- [ ] **Chiński na ekranie** (życzenie właściciela): ten sam mechanizm, druga tabela. Chiński potrzebuje osobnej czcionki, najlepiej tylko ze znakami użytymi w napisach; zacząć od 7" i 4,3",
      a tłumaczenie dać do sprawdzenia osobie znającej język. Duża praca.
- [ ] **Nazwa i logo:** plik ustawień z nazwą, kolorem i obrazkiem startowym; informacja o projekcie i licencji zostaje na ekranie Info.
- [ ] **Stare urządzenia:** nauka pilotów 433 MHz jest na A16; dalej podczerwień, potem podsłuch UART / RS485 (Modbus) z zapisem na SD.
      Tylko własny sprzęt albo za pisemną zgodą właściciela. Kodów pilotów do bram i zamków nie odtwarzać.
- [ ] **Portal:** kilka domów na jednej liście i wczytanie pakietu diagnostycznego. Bez sterowania przez internet.
Przy 230 V, kotłach i gazie program tylko doradza i pilnuje; oryginalne zabezpieczenia zostają, a instalację robi osoba z uprawnieniami.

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


## Zanim projekt otworzymy dla ludzi (25.12.2026)

- Prosty początek: jedna polecana płytka, USB, jedno kliknięcie, działa po kilku minutach. Próba z kimś, kto nie zna projektu.
- Miejsce na pytania i pokazywanie swoich modułów (np. Dyskusje na GitHubie).
- Obietnica na stronie: bez reklam, bez śledzenia, działa bez internetu i bez naszego serwera.
- Wydanie stabilne, łatwy powrót do starszej wersji, lista „sprawdzone / jeszcze nie”, ostrzeżenia przy 230 V i kotle.
- Konta dla obcych dopiero po ustaleniu, kto odpowiada za ich dane.
- Próba kont na SERV: dom połączony, 16 z 16 modułów na koncie. Następny pomysł: aktualizacja zlecana z konta (tylko wersja ze strony projektu, po zgodzie włączonej w domu).

## Aktualizacja ze strony (25.12.2026, zrobione w 0.56, `nowosci.h`)

- Info: "Sprawdz aktualizacje" / "Zainstaluj". Ponawianie po 10 min, 1 h, 6 h, potem raz na dobę; liczba prób zostaje po restarcie.
- Do wyjaśnienia: publiczna 0.33 z włączoną automatyczną aktualizacją pokazywała 0.55, ale sama jej nie zainstalowała.

### Wersja programu awaryjnego na ekranie (26.12.2026, użytkownik chce: v0.66)
- Zrobione w v0.66, na płytce niesprawdzone.
- [x] Info i Ustawienia -> Moduł: linia „Program awaryjny: 1.3”.
- [x] Program awaryjny, ekran Stan: własny numer wersji (dziś widać tylko wersję programu głównego).
- Uwaga: nagłówek programu zawiera wersję ESPHome, nie naszą, więc numer trzeba zapisać osobno (np. program awaryjny w NVS przy starcie, główny po udanej wymianie).

### Kto jest zalogowany (26.12.2026, użytkownik chce: v0.66)
- Zrobione w v0.66, na płytce niesprawdzone.
- [x] Ekran główny: małe imię zalogowanego domownika; bez zalogowanego nic nie widać.
- [x] Domownicy: wszystkie osoby w jednym kolorze, tylko zalogowana w innym odcieniu motywu (`domownicy.h`, dziś brąz 0x5D4037 = uprawnienie "serwis").
      Uprawnienie serwisu zostaje widoczne inaczej, np. małym znaczkiem przy imieniu.
- [x] „Obroc ekran” w tym samym kolorze co inne klawisze; przy okazji przejrzeć pozostałe klawisze o innym kolorze bez powodu.
      Zasada kolorów: zwykły klawisz = kolor motywu; inny odcień = wybrane/włączone; czerwony = kasuje, przerywa, wymaga przytrzymania; zielony = główna akcja ekranu. Klawisze gier zostają kolorowe.

### Pokaz (demo) na module (26.12.2026, użytkownik chce: v0.66 albo osobno zaraz po niej)
- Zrobione w v0.66, na płytce niesprawdzone.
- [x] Ustawienia -> Ekran: „Pokaz”. Moduł sam przechodzi po prawdziwych ekranach (ok. 8 s każdy), na dole pasek z jednym zdaniem opisu i postępem.
- [x] Wykresy bez danych pokazują przykładowe, z napisem „przykład”; niczego nie zapisywać do historii, statystyk ani rankingu.
- [x] Tryb awaryjny jako obrazki (bez restartu modułu), tylko na modułach, które go mają.
- [x] Dotknięcie = koniec i powrót na ekran główny. Pokaz niczym nie steruje (akcje HA, przekaźniki), nie pokazuje PIN-ów, haseł, nazw sieci ani adresów. Budzik i ostrzeżenia go przerywają.
- [x] Opcja „w kółko” na wystawę; na baterii jeden przebieg, żeby jej nie rozładować.
- Uwaga: na zwykłej 2,8" i 3,5" rezyst. zostało ok. 24 kB flash, więc tam wersja krótsza, bez obrazków.

### Co nowego na module (26.12.2026, użytkownik chce: v0.67)
- Zrobione w v0.67, na płytce niesprawdzone.
- [x] Ustawienia -> Moduł, obok Info: „Co nowego”. Wersje jako klawisze, po stuknięciu opis; po aktualizacji pierwsza wyświetla się raz sama.
- [x] Moduły z podziałem awaryjnym i 16 MB: cała historia w programie, spakowana (ok. 19 kB). Zwykłe 2,8", 3,5" rezyst. i kocioł (ok. 15 kB wolnego): tylko kilka ostatnich wersji.
- Pełna historia jest już na stronie (`zmiany.html`); skrócona wersja na module kończy się jej adresem.

### „Sprawdz aktualizacje” w Ustawienia -> Moduł (26.12.2026, użytkownik chce: v0.67)
- Zrobione w v0.67, na płytce niesprawdzone.
- [x] Klawisz razem ze stanem (masz wersję…, jest nowa…) przenieść z Info wprost do Ustawienia -> Moduł, obok Info i „Co nowego”. Z Info znika.
- [x] W Ustawienia -> Sieć i pogoda zostaje, jak użytkownik prosił wcześniej (v0.64). Poprawić drogę w instrukcjach na stronie (`strona/instrukcje.json`) przy wersji stabilnej.

### Pomiar poboru zewnętrznym amperomierzem (26.12.2026, użytkownik chce; do zaplanowania)
- Użytkownik odczytuje miernik, zarządca przełącza stany przez sieć. Cel: ile naprawdę bierze sen (podobno ok. 60 mA, niepotwierdzone), ile kosztuje pobudka co 10 minut i sprawdzanie ostrzeżeń, i jak dokładna jest INA.
- Amperomierz szeregowo w plusie baterii, USB odłączone. Rozruch na zakresie 10 A.
- [ ] Stany po ok. 1 minucie: ekran 100 / 50 / 10 %, zgaszony, oszczędne Wi-Fi, bez Wi-Fi, karta SD, głośnik, lekki sen, głęboki sen; do tego chwila pobudki i 90 s sprawdzania ostrzeżeń.
- [ ] W programie: ręczny tryb pomiaru, który trzyma wybrany stan przez minutę i pokazuje jego nazwę oraz wskazanie INA (dziś etapy testu mają 9 s, głęboki sen 20 s).
- [ ] Głęboki sen drugi raz bez karty SD i osobno sama płytka bez INA i czujników: co bierze prąd we śnie.
- [ ] Sam układ zasilania z baterii (UPS): najpierw bez CYD na wyjściu, potem z uśpionym modułem. Świecą na nim diody, więc może brać sporą część prądu we śnie.
- [ ] "We snie sprawdza co" na module: ostrzeżenie (np. mało węgla) po wybudzeniu ma pokazać okno i zagrać. Po ostrzeżeniu moduł może nie zasnąć przez resztę godziny (liczy od startu); sprawdzić i ewentualnie skrócić.
- Tabela: stan, amperomierz, INA, różnica. Wynik do `strona/wiedza.json`.

## Plan na 0.72

- **Kocioł: pytanie przy „Dodaj załadunek”** (prośba użytkownika 27.12). Okno pokazuje stan z licznika i wynik każdej opcji:
  - na plusie (np. 0,6 kg, zasyp 25 kg): „Zasobnik był pusty” → 25,0 kg, „Dodaj do reszty” → 25,6 kg, Anuluj;
  - na minusie (np. −3 kg, zasyp 25 kg): „Zasobnik był pusty” → 25,0 kg, „Odejmij od zasypu” → 22,0 kg (węgiel wsypany wcześniej,
    niż go wpisano), Anuluj; dziś minus zawsze przepada;
  - „był pusty” robi po kolei to, co dziś dwa przyciski: kończy pomiar porcji, zeruje stan, dodaje zasyp i zaczyna nowy pomiar.
    Nową porcję pokazać przed zapisem („31,0 g, było 30,1”). Dwie pozostałe opcje nie kończą pomiaru.
  - to samo pytanie na module podglądu; przyciski w panelu WWW i Home Assistancie zostają bez pytania.
- **Kocioł: uporządkowanie ekranów** (prośba użytkownika 27.12: „ciężko się połapać”). Propozycja, układ do potwierdzenia przez użytkownika:
  - dziś: Zasyp (zasobnik, załadunek, kalibracja z zasypu, popielnik), Spalanie (wykres i podsumowania), Liczniki (lista załadunków,
    liczniki, kalibracja tacką), a gramy na załączenie dopiero w Ustawienia funkcji -> Podajnik;
  - **Węgiel** (codzienne): stan zasobnika, dodanie załadunku z pytaniem, korekta stanu, lista ostatnich załadunków z „Usuń”;
  - **Spalanie** (tylko oglądanie): wykres, średnie, podsumowania, liczniki A/B i pompy z „Zeruj”;
  - **Porcja** (gramy na podanie): liczba z -/+ 0,1 g, wynik z zasypu, pomiar tacką jako druga metoda;
  - **Popiół**: popielnik, ważenie, % popiołu i pojemność;
  - Ustawienia funkcji: tylko to, co ustawia się raz (wejścia, czujniki, pojemność zasobnika, ostrzeżenia, cena, dzień i noc).
  - „Zapisz wynik” w pomiarze tacką bez pomiaru ma napisać na ekranie, dlaczego nie zapisał (dziś trafia to tylko do dziennika).

## Podobne projekty: sterowanie rekuperatorem Brink (przegląd 27.12.2026)

- **OpenTherm, ESPHome, Renovent HR:** https://github.com/sincze/esphome-brink-renovent-hr – temperatury, przepływ, ciśnienia, kod błędu, brudny
  filtr, wydajność 0–100 % i bypass; ścienny przełącznik działa równolegle. Wemos D1 Mini + nakładka DIYLess Master OpenTherm. Instrukcja
  Renovent HR Small (3. wydanie, 2007, rozdz. 5.5.2 i rys. 9.2) pokazuje OpenTherm: 2 śruby na górze urządzenia obok RJ12, biegunowość obojętna,
  przewód min. 0,8 mm²; eBUS w niej nie ma. Do potwierdzenia na naszym egzemplarzu. Nigdy wprost do ESP (7–15 V), tylko przez nakładkę.
  Pomysł: osobny mały ESP, najpierw sam odczyt, biegi zostają na A6. Parametry TSP były sprawdzane na innych modelach, nie na Small.
  HR Small nie ma bypassu (U4, U5, I8, I9 „n.a.”), więc znany kłopot z bypassem go nie dotyczy. Menu pokazuje: przepływ, ciśnienia, temp. z dworu
  i z domu, ochronę przed mrozem; temperatur za wymiennikiem nie (czujniki niepodłączone fabrycznie) → nasze DS18B20 w kanałach.
  Ustawienia: U1–U3 = m³/h biegów (50–180), I2 = bieg, gdy żaden styk nie jest zwarty (0–3, fabrycznie 1), I4–I6 = który styk to który bieg.
  Gotowce: TinyTronics „OpenTherm Master Board ESP32-S3” (14,50 €), DIYLess shield (14 €), adapter Ihora Melnyka; albo płytka uniwersalna
  z 2 × PC817 (https://github.com/agasy18/esp32-opentherm-perfboard). Transoptorów wejść A6 nie użyjemy: idą przez PCF8574, za wolno.
- **Płytka ESP32 z przekaźnikami, Renovent Excellent:** https://github.com/dkwolf1/Brink-PCB – styki NO bez napięcia, najwyżej jeden zwarty,
  jak u nas. Ostrzeżenia autora: linia filtra może mieć ok. 24 V (zmierzyć, nie łączyć wprost z ESP32), masa Brinka to nie musi być masa ESP,
  sama blokada w programie nie wystarcza przy starcie i resecie, kolory żył RJ12 nic nie znaczą.
- **RJ12 albo eBUS, Renovent Excellent 400:** https://github.com/christiaanderidder/brink-renovent-hru – przełącznik RJ12 ma pierwszeństwo przed eBUS.
- **Nawiewniki z serwem:** https://github.com/TonyBrobston/yet-another-smart-vent – uwaga o wzroście ciśnienia przy zamykaniu kratek; w planach autora
  otwieranie kratki po utracie łączności ze sterownikiem.
- **Ekrany do HA na CYD:** https://github.com/MaxGramser/homeassistant_espscreen (Tessera) – układ kafelków edytowany w HA i wysyłany bez wgrywania programu.

## Do uzgodnienia z właścicielem (28.12.2026, nic nie zaczynać)

- **RAM – decyzja właściciela 28.12: wprowadzać w następnych wersjach po kolei** (wyniki i kolejność niżej, „Pamięć RAM: pomiary”); jeden rdzeń dopiero po próbie na jednym module i pokazaniu wyników.
- **Samochód z linią K (OBD, KWP1281):** układ L9637D; obroty, temperatura, napięcie, błędy. Moduł musi pytać, samo słuchanie nic nie da.
- **CAN napędu z wtyczki licznika (CAN H / CAN L):** sam nasłuch, układ SN65HVD230 (3,3 V) równolegle, bez dodatkowych 120 Ω, najpewniej 500 kb/s. Najpierw sprawdzić, czy przewody w tej wersji są obsadzone.
- **Napisy w zegarach zamiast RDS:** trójprzewodowa szyna FIS (ENA, CLK, DATA, 5 V), dwie linijki po 8 znaków; konwerter poziomów, moduł między radiem a licznikiem.
  Do podejrzenia: VAGFISReader, VAGFISWriter (sprawdzić licencję). Piny potwierdzić na schemacie auta.

## Samodzielne wykrywanie czujników i modułów, CYD 2,8" (28.12.2026, z wątku „Wolne piny”)

Ustalone z właścicielem:
- Szukanie po instalacji i na przycisk, nie przy każdym starcie. Tylko bezpieczne piny, wyjść nie przełącza. Drobne lutowanie dopuszczone, karta SD zostaje, dioda RGB niepotrzebna.
- Znalezione układają się i podpisują same, nazwy do zmiany. Po ponownym szukaniu: bez zmian = „Wszystko OK”, nowe = pytanie o dodanie, brakujące zostaje jako „brak” (usuwa tylko użytkownik).
- Raport z pracy: braki odczytu, dziwne skoki, zamrożona wartość, stan modułów.
- **Zrobione w 0.77 (na płytce jeszcze niesprawdzone): BMP280/BME280** (samodzielne wykrywanie, kafelek, HA, wykres, SD). **Zrobione w 0.78 (na płytce z czujnikiem niesprawdzone):** porównanie z zapisaną listą. Pomysł: przeliczenie ciśnienia na poziom morza z wysokości miejscowości z Open-Meteo. Potem: raport (0.79), układanie i nazwy, wykrywanie fotorezystora („zakryj”, „odsłoń”).

Piny I2C: polecane IO23 + IO19 (linie karty SD, razem z INA; lutowanie) albo CN1 IO27 + IO22 (bez lutowania, ale wtedy bez DHT i DS18B20).

Uwagi do wdrożenia: publiczna 28 nie ma miejsca we flashu, więc najpierw tylko 28p; `UrzUst.opis` (200 znaków) się ucina, ale zmiana rozmiaru kasuje zapis szukania, więc lista modułów pod osobnym kluczem NVS; historię pomiarów liczyć z RAM-em.

Niezatwierdzone: mapa pinów na ekranie, rada „co gdzie włożyć”, ostrzeżenie o konflikcie adresów (np. PCA9685 i INA na 0x40), czerwona kropka przy czujniku z problemem, przejęcie nazwy i historii po wymianie czujnika.

## Pamięć RAM: pomiary (28.12.2026, program 28p 0.75 w emulatorze, bez Wi-Fi)

Emulator nie ma Wi-Fi, więc wolny RAM wychodzi tam o kilkadziesiąt kB większy niż na płytce; porównywać tylko różnice.

| Co | Zajmuje |
|---|---|
| zmienne stałe (.data + .bss) | 82 kB |
| napisy, przyciski i style ekranu głównego (LVGL, stale w pamięci) | ok. 30 kB |
| bufor rysowania ekranu | 19 kB |
| stosy zadań systemowych | ok. 25 kB |
| ustawienia NVS 448 kB (spis stron) | 9,4 kB |
| spis pozycji ustawień kotła (`KocUI::poz`, 125 wierszy) | ok. 5 kB |
| encje na stronie modułu (`add_entity_config`) | 2,6 kB |

Na prawdziwej płytce z Wi-Fi (Mobilna1, 0.77, 5 minut po starcie, bez dotykania ekranu): po starcie 61 kB, potem 47–56 kB, największy blok 34 kB,
najmniej 20 kB około 14. sekundy, w chwili sprawdzania aktualizacji przez https. W 0.76 na tej samej płytce, przy chodzeniu po ekranach: 48–50 kB, najmniej 22 kB, blok 29 kB.

Kolejność prac:
1. **Zrobione w 0.76:** spis pozycji ustawień powstaje dopiero przy otwarciu ustawień (`KocUI::spis()`), a stan rekuperatora (`rek_http.h`, zadanie z 4 kB stosu co 5 s) jest pobierany tylko przy otwartym ekranie.
2. **Do 0.78 (decyzja właściciela 28.12):** płytszy spadek RAM-u przy sprawdzaniu aktualizacji (61 → 20 kB w 14. sekundzie po starcie). Sprawdzać później, w spokojnej chwili, i nie razem z innymi połączeniami https.
   Dynamiczne bufory mbedTLS już są włączone (IN 16384, OUT 4096); mniejszy IN tylko po sprawdzeniu, jakie rekordy TLS wysyła GitHub. Zmierzyć na płytce przed i po.
   „Dom z daleka” rozłączany przy zgaszonym ekranie: do zmierzenia. Mniej encji w HA (jest ich 84, zysk szacowany na 3–6 kB): odłożone, mało daje.
3. Odłożone (właściciel: „niezbyt”). Jeden rdzeń (`CONFIG_FREERTOS_UNICORE`): **+16 kB zwykłego RAM-u** (118 → 134 kB), najniższy stan 108 → 124 kB, największy blok 108 → 124 kB.
   Dodatkowo z `CONFIG_ESP32_IRAM_AS_8BIT_ACCESSIBLE_MEMORY` ok. 80 kB pamięci kodu na bufory https (`CONFIG_MBEDTLS_IRAM_8BIT_MEM_ALLOC`; z mapy pamięci, z siecią niesprawdzone).
   Program startuje i przechodzi ekrany w emulatorze. Do sprawdzenia na płytce: płynność, radio, Wi-Fi. `pobor_praca.h` uruchamia zadanie na rdzeniu 1 – przed próbą poprawić.
4. Odłożone, wymaga dobrego planu, bo z układów korzysta wiele funkcji. Ekran główny budowany tylko w wybranym układzie zamiast wszystkich naraz: do ok. 15 kB, dużo pracy.

**Odrzucone: `sram1_as_iram`** (+40 kB na kod). Zysku w zwykłym RAM-ie nie da, a płytka ze starym bootloaderem po aktualizacji przez sieć nie wstanie (opis opcji w ESP-IDF).

## Podobne projekty: panele z ekranem i samochód (przegląd 28.12.2026, pomysły do wyboru przez właściciela)

- **Tessera** (dawniej ESP Screens): https://github.com/MaxGramser/homeassistant_espscreen – CYD 2,8" do 10,1", edytor kafelków w HA, alert na wszystkich ekranach z automatyzacji. AGPL.
- **EspControl:** https://github.com/jtenniswood/espcontrol – panel HA ustawiany na stronie w urządzeniu, kopia ustawień. Licencja niekomercyjna.
- **HomeTiles:** https://github.com/GalusPeres/HomeTiles – panele 4–10,1", 24 rodzaje kafelków, wersja na Windows i pokaz w przeglądarce, dziewięć języków. MIT.
- **openHASP:** https://github.com/HASwitchPlate/openHASP – ekran sterowany przez MQTT, bez Home Assistanta. MIT.
- **NSPanel Easy:** https://github.com/edwardtfn/NSPanel-Easy – każda zmiana sprawdzana budowaniem, limitem pamięci i startem w emulatorze.
- **Tactility:** https://github.com/ByteWelder/Tactility – system z aplikacjami ładowanymi z karty SD. GPL-3.
- **Alarm z breloczkami RFID:** https://github.com/fbertet/alarm-panel – MIT.
- **Samochód:** https://github.com/VaAndCob/ESP32-OBD2-Gauge (2,8", zegary OBD2, archiwalne, licencja niekomercyjna), https://github.com/jctoledo/blackbox (GPS i czujnik ruchu, MIT),
  https://github.com/Lateef20/car-telemetry (NEO-6M, wykrywanie przejazdu z GPS i akcelerometru, wysyłka tras po powrocie do domu).
- **Pomysły:** Bociek w przeglądarce do wypróbowania; przycisk obecności „kto w domu”; ekran budzony radarem LD2410 (pin); lista zakupów; tanie godziny prądu; „gdzie zaparkowałem”;
  wymiana ustawień i układów między użytkownikami; start w emulatorze przed publikacją; breloczek RFID zamiast PIN-u.

### Program awaryjny 1.6: stały pasek zasięgu i baterii (28.12.2026, użytkownik chce; napisane, na płytce niesprawdzone)
- Przez cały czas w trybie awaryjnym, na każdym ekranie, widoczne: zasięg (dBm) i bateria (V, %, mA, ładowanie) oraz małe wykresy obu z ostatniej godziny.
- Jest już: odczyty zasięgu i baterii (INA219 / INA3221) oraz duże wykresy na ekranach Sieć i Bateria. Brakuje wspólnego paska i małego wykresu.
- Do ustalenia: miejsce na ekranie 320x240 (przyciski Naprawy) i czy pasek ma być też podczas wgrywania. Rysowanie nie może opóźniać wgrywania.
- Ostatnia godzina zaczyna się od wejścia w tryb awaryjny, chyba że program główny zostawi swoje ostatnie próbki.
- Wolne ok. 68 kB z 1 MB. Próba najpierw na Mobilna1 (ma miernik), po niej reszta.

### Miernik prądu z INA219 / INA3221 (zrobione w 0.86, na płytce niesprawdzone)
- Czwarte źródło licznika obok impulsów: „miernik INA, kanał 1-3”, jednostki Ah i Wh, statystyki i wykres jak w liczniku.
- Najpierw wybór, co mierzy kanał: bateria tego modułu / inne urządzenie / wyłączony. Dziś moduł bierze każde ok. 2,5-4,5 V za własną baterię (procent, nauka pojemności, oszczędzanie, usypianie). Osobno wartość bocznika kanału.
- Ekrany: Miernik (V, A, W, Ah, Wh, min / max / średnia, mały wykres), Statystyki (dziś, 7 dni, 30 dni, koszt), Test, Wynik testu.
- Test: długość 1 min - 24 h, wykres sam zmienia skalę (stała liczba punktów, łączenie po dwa z zachowaniem min i max). Skok prądu utrzymany kilka sekund zaczyna nowy etap z czasem, średnią, min, max i mAh; nazwę etapu można zmienić. Najwyżej ok. 20 etapów. Zapis CSV na kartę.
- Badany moduł z naszym programem może sam podawać nazwy etapów przez sieć modułów (jak `test_poboru`); po zniknięciu z sieci zostaje plan czasowy.
- Standard testu poboru: 35 s na etap (3 pomiary), jeden przebieg.

## Osiem DHT22 na jednym pinie (do zrobienia później, potwierdzone 30.12)

- Drugi PCF8574 (ten z tyłu LCD jest zajęty) trzema nogami steruje 74HC4051, który dołącza jeden z 8 czujników do jednego pinu danych CYD. Wszystkie DHT mają stałe zasilanie 3,3 V. Do 4051 potrzebny jest dwukierunkowy tor (jest) i rezystor podciągający przy każdym czujniku.
- Program czyta po kolei, jeden czujnik najwyżej co 2 s, więc każdy co kilkanaście-kilkadziesiąt sekund.
- Odrzucone: wspólna linia danych i zasilanie każdego DHT z nogi ekspandera (wyłączone czujniki zasilają się przez linię danych, a PCF8574 w stanie wysokim daje ok. 0,1 mA).
- Przy okazji: wejścia z nazwami na PCF8574 (drzwi, zalanie, przycisk); SC16IS750/752 jako dodatkowy UART; TCA9548A dla czujników I2C o tym samym adresie; SHT3x jako pełny czujnik.

## Moduły w szufladzie (zdjęcia z 30.12) i do czego pasują

- 2 × MCP23017 (16 wejść/wyjść, I2C 0x20-0x27): zielony QYF-881 i czarny na MCP23017/MCP23S17 (wersja S to SPI, trzeba sprawdzić). Te same adresy co PCF8574, więc szukanie dziś nazwie go PCF; do rozpoznania po rejestrach. Ma prawdziwe wyjścia 0/1 i podciąganie, więc lepszy od PCF do sterowania 74HC4051 (8 × DHT) i do wejść z nazwami.
- PCF8574T HW-171 (zworki adresu), płytka LC Technology do LCD1602/2004 (układ podobny do PCF8574, kolejność nóg może być inna niż w HW-61).
- INA3221 drugi egzemplarz, boczniki 0,1 Ω (do ok. 1,6 A na kanał), adres zworką 0x40-0x43.
- Czujnik ruchu AM312 (wyjście 3 V): budzenie ekranu, alarm.
- Radio 433 MHz: RX470C-V01 (dobry odbiornik) i nadajnik z kwarcem 13,56 MHz; FS1000A i MX-RM-5V (słaba para, odbiornik daje 5 V).
- Przetwornica LTC3780 góra-dół (5-32 V na 1-30 V, ograniczenie prądu, odcięcie przy niskim napięciu).

### Plan ustalony 30.12
- 0.93: rozpoznanie MCP23017 i PCF8574, wejścia z nazwami, czujnik ruchu na IO35 (na razie bez lutowania, GPS odłączony). 0.94: wyjścia i przekaźniki (włącza tylko użytkownik, po restarcie wyłączone) (zrobione); 0.95: próba 8 × DHT22 wprost na nogach MCP23017 (bez 74HC4051: szybki odczyt portu przy 400 kHz; 74HC4051 jako plan B).
- Radio 433 MHz na samym końcu: odbiór IO35, nadawanie IO4, GPS na czas prób odłączony. Tylko lampy i gniazdka, bez bram i zamków.
- Na przyszłość: piny diody RGB (IO4, 16, 17) i fotorezystora (IO34) jako dodatkowe wejścia i wyjścia.

### Próby prosto z domowego komputera (od 0.94, ustalone 30.12)
- `narzedzia/proba_m1.py`: komputer w domu buduje wersję z gałęzi i wgrywa ją na moduł do prób (raz po kablu program awaryjny ze stałym hasłem, potem Wi-Fi). Na GitHub trafiają dopiero sprawdzone wersje. Numery prób: 0.93.1, 0.93.2.

### Ustawienia → „Aktualizacje” (pomysł z 30.12)
- Jeden nowy klawisz w Ustawieniach zbiera wszystko o aktualizacjach: moja wersja i wersja na stronie, „Sprawdz aktualizacje”, „Aktualizuj” / „Pozniej”, „Aktualizuj automatycznie”, „Nowosci miedzy modulami”, historia „Co nowego”, wersja programu awaryjnego. Znikają z dotychczasowych miejsc (Moduł, Sieć i pogoda, Info).
- Po znalezieniu nowej wersji moduł pokazuje, co się zmieni: wszystkie wpisy od wersji posiadanej do nowej (np. 0.90 → 0.93 = zmiany 0.91, 0.92 i 0.93), najnowsze na górze. Dopiero pod spodem „Aktualizuj”.
- Skąd dane: mały plik ze zmianami ostatnich wersji (PL i EN) obok manifest.json w tym samym kanale; robi go `narzedzia/zmiany.py`. Pobierany tylko po sprawdzeniu aktualizacji (jedno połączenie https, RAM), bez niego aktualizacja działa jak dotąd.
- Zwykła płytka 2,8" nie ma na to miejsca (ok. 0,5 kB wolnego): tylko wersje z programem awaryjnym.

## Przy następnej wersji na 3,5" i 4,3"

- **Wykres trzech dni spalania na ekranie głównym** ma wypełnić cały kafelek (poprawka jest we wspólnym kodzie od 0.94.9, zrobiona dla 7"). Po wgraniu na 3,5" (oba rodzaje) i 4,3" obejrzeć na ekranie: szerokość trzech dni, napis z datą w jednej linii, słupki nie nachodzą na napis. To samo dla małego wykresu 24 h (akwarium, czujniki).

## Rodzaje klawiszy (1.01.2027, zrobione w 0.96, proba na module przed nami)

- Ustawienie "Klawisze" zaraz pod "Motyw", osobne dla kazdego modulu, dziala z kazdym motywem.
- Szesc rodzajow: Plaskie, Metaliczne (gora 100 %, dol 60 %), Polysk, Z krawedzia, Z obwodka, Polysk z krawedzia.
- Przejscie tonalne dzis liczy `MOTYW_CIEN` w `motywy.h` (Metaliczny, Srebrny, Srebro noc); jasna kreska i krawedz dojda w stylu przyciskow.
- Najpierw proba na jednym module 2,8" (ekran pokazuje mniej kolorow niz makieta).

## Nowe ekrany główne (1.01.2027, zatwierdzony układ A)
1. **0.95:** zegar z dużymi kaflami czujników, max i min z 24 h i od resetu, ikony stanu, strzałki. Działa przy prawej stronie „auto” i bez własnych kafelków; reszta ma dotychczasowy układ.
2. **0.99, próba:** kilka kompozycji (3-5) przesuwanych palcem jak panele Home Assistanta. Siatka 4 x 3 na 320x240: kafel 74x62, odstęp 4, pola 1x1, 2x1, 2x2, 4x1, 4x2. W RAM tylko ta, którą widać.
3. Edycja na ekranie i propozycje po wykryciu nowych modułów.
- **Ekrany przesuwane, krok 3 (edycja na ekranie i propozycje): zrobione w 1.00 (1.01.2027), do próby na module.** Zostało: układy ekranów w kopii ustawień.
