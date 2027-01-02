# Dziennik prac

Kiedy pracowaliśmy, ile to trwało i co z tego wyszło. Czas polski, liczony od pierwszej do ostatniej
wiadomości w wątku zarządcy (przybliżony, razem z czekaniem na kompilacje). Najnowszy dzień na górze.

| Sesja | Godziny | Czas | Wynik |
|---|---|---|---|
| wt./śr. 22–23.12.2026 | 23:10 – trwa (stan na 3:11) | ok. 4 h | v0.30 na PogPraca i 7", kolejne moduły w kolejce; v0.31 napisana, skompilowana na 2,8" |

## 22–23.12.2026 (wtorek wieczorem / środa w nocy)

- **23:10–23:45, plan i start.** Przegląd komputerów i wątków, decyzja: jeden program na wszystkie moduły.
  Wspólny katalog `firmware/moduly`; logi ESPHome na INFO, dziennik zdarzeń zostaje.
- **23:45–0:20, porządki.** Miasto i współrzędne przeniesione do secrets.yaml. Kompilacje v0.28 na 2,8", 7" i 4,3".
  Rozpoznane płytki na USB, kopia pamięci sterownika na ESP8266. Przegląd strony i repozytorium.
- **0:35–1:20, testy i bateria.** v0.28 wgrana na PogPraca, PogPiwnica i Webasto. Ochrona baterii z Mobilna1
  przeniesiona do wspólnego programu (v0.29), kompilacja na trzy płytki. Założony notatnik pomysłów.
- **1:20–1:36, potwierdzanie ostrzeżeń (v0.30).** Obraz i dotyk na v0.28 potwierdzone, v0.28 także na pog-st7789.
  Znalezione cztery przyczyny, dla których „Rozumiem” nie uciszało wszystkich modułów; poprawka napisana,
  17 testów logiki przechodzi.
- **1:36–2:06, moduł 7".** Moduł podpięty po USB, kopia całej pamięci. v0.29 działa na PogPraca, v0.30 skompilowana
  na 2,8", 7" i 4,3". Odnaleziona poprawka obrazu 7.02 z osobnej gałęzi, przeniesiona do wspólnego programu.
- **2:06–3:11, v0.31.** Ekrany baterii (wykres na całym ekranie, podsumowanie, kolory, zapis wykresu na SD),
  wiadomości na ekranach z odpowiedzią dotykiem, czysty moduł startuje jako Odbiór. Testy logiki przechodzą.
  Moduł 7" działa na 0.30-7.02: obraz i dotyk potwierdzone. Program kompiluje się już także w chmurze.

- **3:11–3:55, wgrywanie.** v0.30 na wszystkich modułach 2,8" z kolejki (także Kocioł, z zachowaniem liczników),
  v0.31 na PogPraca i Mobilna1. Ekran danych baterii uproszczony, mieści się bez przewijania.
- **rano, do ok. 7:10, małe płytki.** Czujniki 0.2.0 (ESP8266, ESP32, S2 Mini, C3 OLED, T-Display) wchodzą do sieci
  modułów: oddają pomiary, pokazują ostrzeżenia, przycisk „Rozumiem”. Rekuperator 0.1.8 pamięta potwierdzenie.
  25 testów logiki przechodzi; cztery programy z rodziny ESP32 skompilowane. Wgranie zlecone na SERV o 10:36.
- **10:36–11:30, małe płytki dalej.** 0.2.1 działa na ESP8266, C3 i T-Display: ostrzeżenie widać na wszystkich,
  „Rozumiem” zamyka je wszędzie. Napisane 0.3.0: czujniki I2C z wykrywaniem, wariant ESP8266 z I2C, osiem stron
  na T-Display, cisza nocna diody, opis podłączenia na stronie. C3 i T-Display skompilowane, testy na SERV zlecone.
  Obie płytki 3,5" pojemnościowe: kopie pamięci i opis sprzętu gotowe.
- **11:30–12:45, 4,3" i 3,5".** 4,3" działa na v0.31, ustawienia zachowane. Rekuperator zaktualizowany do 0.1.8.
  Wspólny program działa na 3,5" pojemnościowym (JC3248W535): obraz i dotyk potwierdzone, karta SD i Wi-Fi też.
  Dopisana bateria na 3,5" (samo napięcie), skompilowana na 3,5" i 2,8". Test ekranu dla białego CYD gotowy.
- **12:45–13:45.** Bateria na 3,5" (35.02) wgrana. Biały CYD żyje: ekran sprawny, dodane ustawienie szybkości `ekran_spi`.
  ESP8266 z I2C nie mieścił się w IRAM; po poprawce 0.3.0 działa i sam wykrywa BMP180. Napisana warstwa na 3,5" rezystancyjny.
- **13:45–14:00.** Znaleziona przyczyna białego ekranu CYD: wybór sterownika działał dopiero po starcie ekranu; poprawione,
  obraz i dotyk potwierdzone na płytce. 3,5" rezystancyjny działa na wspólnym programie. Napisany rekuTEST: rekuperator
  z 16 serwami na PCA9685. Strona: obie płytki 3,5" dodane do instalatora i opisów.
- **14:00–15:05.** Strona i kanał testowy opublikowane (moduły 0.31, czujniki 0.3.0, obie płytki 3,5"); poprawiony błąd
  budowania ESP8266. Nowa płytka KinCony KC868-A6: program rekuperatora działa, widzi ekran, zegar, wejścia, przekaźniki
  i PCA9685. rekuTEST działa na ESP32 DevKit. PogPraca po poprawce ekranu w porządku. Wariant ESP8266 z 4 DHT w repo.
  Szkic kreatora obudów na gałęzi `kreator-obudow`.
- **15:05–16:10.** Potwierdzone na płytkach: przekaźniki i OLED na KC868, obraz na PogPraca. Na gałęzi `v0.32`: praca awaryjna
  rekuperatora, strażnik modułów, kopia ustawień. Demo na stronie: ekran modułu 2,8" do poklikania w przeglądarce (pl i en).
  3,5" rezystancyjny: użytkownik potwierdził, że działa bardzo dobrze. S2 Mini w trybie BOOT, wgranie 0.3.0 zlecone na SERV.
- **16:10–17:25.** Wiadomości na ekranach potwierdzone. S2 Mini na 0.3.0. Nowa płytka KC868-A16: program z klawiszami, menu na LCD
  i czterema trybami (rekuperator, kocioł, akwarium, czujniki); klawisze skalibrowane, wszystkie tryby sprawdzone na płytce (0.3.0).
  Napisane i skompilowane: menu serwisowe na A16 (0.4.0) oraz panele domowników za PIN-em 3x3 i menu serwisowe na ekranach dotykowych (v0.32).
- **17:25–18:00, awaria KC868-A16.** Trzy minuty po wgraniu 0.4.0 płytka stanęła i nie startuje. Po wyjęciu modułów radiowych
  433 MHz (P2, P7: blokują tryb DOWNLOAD) ESP32 odpowiada po USB, ale pamięć flash nie, także po dwóch pełnych odcięciach zasilania.
  Przyczyna nieznana; 0.4.0 nie jest sprawdzona na płytce i nie trafia dalej.
- **18:00–18:50.** v0.32 na PogPraca i Mobilna1: panele domowników sprawdzone (PIN, panel 3x3, Harmonogram), bez restartów i różnic
  w ustawieniach. Pierwsza KC868-A16: przy zwykłym starcie z pamięci flash idą same 0xFF, odłożona. Druga KC868-A16 działa na 0.3.0
  (OTA ze starego programu), klawisze wymagały kalibracji. Poprawiony powrót z ekranów otwartych z panelu.
- **18:50–19:30.** Przycisk z panelu domownika przełącza lampę w Home Assistancie (potwierdzone). Ściąga projektu dla przyszłych wątków.
  Napisane, jeszcze bez prób na płytkach: T-Display 0.4.0 (bateria, usypianie, pilot), raport dnia (v0.32),
  ochrona baterii na 3,5" pojemnościowym (35.03), KC868-A16 0.5.0 (radio 433 MHz, wersja na ekranie głównym).
- **19:30–20:00.** v0.32 z raportem dnia na PogPraca i Mobilna1, 35.03 na 3,5" pojemnościowym: działają bez restartu, ustawienia bez zmian.
  KC868-A16 nr 2 (.117): wgrana 0.5.0. Obudowa do 3,5" rezystancyjnego: pierwszy projekt z przymiarką, wymiary ze zdjęcia, jeszcze niedrukowana.
- **20:15–20:45.** KC868-A16 0.6.0: skanowanie i zapamiętywanie pilotów 433 MHz na LCD, nazwy, czynności, dziennik (21 prób na komputerze, skompilowane).
  Obudowa 3,5": zawieszki i ich osłony w kształcie krzyżyka.
- **20:45–21:35.** 4,3" (43.03): wspólny program 0.32 i katalogi radia Święta (21 stacji) i Morock (24). KC868-A16 nr 2: 0.6.0 wgrana.
  Program 0.33: gry Bomba (4 poziomy), Potworki (błędy, ustawienia) i Saper (widoczne bomby). Próba na komputerze z biblioteką ekranu:
  plansza Sapera 4,7 kB zamiast 45 kB, 16 testów zasad. Kompilują się 2,8", 3,5" i 4,3".
- **21:15–22:00.** 0.33 na PogPraca: gry sprawdzone przez użytkownika, bez restartu, wolny RAM 34 kB (najmniej 12 kB). Wersja uznana za stabilną na CYD 2,8".
  Kompilują się już wszystkie ekrany: 3,5" R (Flash 90,6%) i 7" (23,2%). Próba pilotów na KC868-A16 nr 2: 11 kodów bez pomyłek, 0.6.1 wgrana.
  Od teraz kopie pamięci płytek tylko wtedy, gdy nie ma źródła programu.
- **22:00–23:00.** Wydanie `v2026.12.23` (CYD 2,8" 0.33), naprawiona publikacja czujników na stronie. 3,5" z radiem i pozostałe CYD: wgrywanie 0.33.
  0.34: gracze zalogowani PIN-em, punkty, rankingi, podsumowanie Bomby, poziomy Sapera. 0.35: wspólny ranking przez sieć modułów (52 próby na komputerze).
  0.36: okno „Trwa aktualizacja” z paskiem postępu.
  0.37: ranking liczony z najlepszych wyników, nie z liczby partii. Wszystkie CYD 2,8" w sieci mają co najmniej 0.33. A16 0.6.2: przyczyna restartu.
- **23:00–23:30.** 0.37 na PogPraca i Mobilna1. T-Display 0.4.1: koniec pętli restartów. Obudowa 3,5" v2 po pierwszym druku: otwory przy karcie SD
  o 1 mm, docisk płytki o 0,5 mm. 0.38 na PogPraca i Mobilna1: najmniejszy zapas RAM od startu 21 kB (było 11) i 32 kB (było 23). Strona: aktualny stan modułów 2,8", podgląd linku, poprawka na telefonie;
  tag nie publikuje strony sam, tylko uruchamia bieg na `main`.
  Publikacja strony czeka na paczkę i próbuje drugi raz, bo GitHub pokazuje ją z opóźnieniem.
- **24.12, 0:00–1:10.** 3,5" rezystancyjny na 0.38, rozpoznany jako `ESP32-035`. 0.39 (przypomnienia, koszt tygodnia, tryb dla dzieci) na PogPraca bez
  restartu. 4,3": 0.38–0.39 zawieszają się po starcie, dopisany zapis stosów (43.05). KC868-A6: OLED i przekaźniki potwierdzone.
  S2 Mini 0.3.1 i ESP8266 0.3.0 w sieci modułów, C3 OLED sprawdzony. 0.40: mniejsze skoki RAM, kompiluje się na wszystkich ekranach, próba na PogPraca w toku.
- **24.12, 1:10–2:00.** 0.40 na PogPraca: 10 minut bez restartu, ale w pierwszej minucie tylko 8 kB wolnego RAM, więc nie idzie dalej. 0.41: wspólne panele
  domowników i mniejszy skok po starcie. 4,3": układ Wi-Fi (C6) zaktualizowany 2.3.2 -> 3.1.0. 0.42: oszczędzanie RAM z przełącznikami i krótsze Menu;
  stały RAM na 2,8" 45,0% zamiast 47,8%, 17 prób przenoszenia historii na komputerze. A16 0.6.3: bezpieczna praca bez LCD. KC868-A6 0.2.1: strony OLED
  przyciskiem. 0.42, 0.6.3 i 0.2.1 jeszcze bez prób na płytkach.
- **24.12, 2:00–2:50.** Próby 0.42, A16 0.6.3 i KC868-A6 0.2.1 na płytkach zlecone. Portal 0.2.0: konto domowe, lista modułów, pokaz (gałąź `portal`).
  Wątek o promocji projektu. 0.43 (gałąź `v0.43`): historia 7 dni i dziennik we flashu, w RAM bieżąca godzina i 8 wpisów;
  21 prób historii i 18 prób dziennika na komputerze. Jeszcze bez próby na płytce. 0.42 nie weszła na PogPraca przez Wi-Fi (4 próby); w 0.43 poprawka buforów Wi-Fi.
- **24.12, 3:00–3:20.** Plany Guan Lab z wątku marketingowego przejrzane i wpisane do `pomysly.md` jako kierunki rozwoju programu.
- **24.12, 4:15–4:45.** 0.43 na PogPraca i Mobilna1: wgrana po USB, kontrola 310 s bez restartów i błędów, potem 3 udane aktualizacje przez Wi-Fi.
  Na PogPraca historia (39 godzin) przetrwała restart i aktualizacje. Wygląd ekranów jeszcze niesprawdzony. 4,3": zawieszenie ok. 4:06 mimo nowego C6,
  zapis USB czeka na następne.
- **24.12, rano.** 0.44 (gałąź `v0.44`) z pomysłów testera: poziom Koszmarny w Bombie i gra Memory. Sprawdzone na komputerze
  z biblioteką ekranu, potem wgrana przez Wi-Fi na PogPraca i Mobilna1: 5 min bez restartów, najmniej wolnego RAM 42 kB. Użytkownik potwierdził:
  dawne wyniki zostały. Wspólny ranking najpierw wyglądał na działający, potem okazało się, że się rozjeżdża.
- **24.12, przed południem.** 0.45 (gałąź `v0.45`): moduły z 0.44 odrzucały nowy pakiet z wynikami (filtr typów w `synchro.h`), naprawione.
  Nowy test `narzedzia/test_ranking.cpp` prowadzi pakiety prawdziwym kodem odbioru: 0.44 przechodzi 6 z 30 prób, 0.45 wszystkie.
  Każda gra ma pięć poziomów. Wgrana przez Wi-Fi na PogPraca i Mobilna1: 5 min bez restartów, najmniej wolnego RAM 46 / 37 kB,
  wyniki z Mobilna1 dochodzą na PogPraca (4 wpisy w logu); w drugą stronę jeszcze niepotwierdzone na płytkach.
  4,3": znaleziony powód zawieszeń, główna pętla czekała bez końca na układ PPA obracający obraz. 43.06 obraca procesorem. 43.05 zawiesiła się 4 razy (5:00, 6:19, 9:56, 10:26), za każdym razem w PPA;
  43.06 od 10:27 na płytce, pierwsze 6 min czyste, zapis USB trwa.
  A16 nr 2: 0.6.3 wgrana przez Wi-Fi, 5 min bez dodatkowego restartu, wyjścia bez zmian, lista pilotów została (użytkownik sprawdził na LCD).
  Wemos D1 mini z OLED (.101): wspólny program czujników z ekranem 64x48, 5 min bez restartu. Strona: spis wyświetlaczy i procesorów ESP.
- **24.12, ok. południa.** Turkus: 0.33 -> 0.45 przez Wi-Fi, 7 min bez restartu, wolny RAM min. 68 kB, wyniki gier przychodzą; dołączył do modułów testowych.
  0.46 (gałąź `v0.46`): oszczędzanie baterii w trzech stopniach, 35 prób na komputerze. Jeszcze bez próby na płytce.
  Pomiar 0.46 na 2,8": gry zajmują ok. 16 kB Flash (0,9 % miejsca na program) i 1,1 kB RAM tylko w czasie gry.
  Obudowa do KC868-A6 (projekt 3D, bez wydruku): tył i pokrywa na 6 wkrętów M3x12, komora na przewody 230 V, zawieszki krzyżyki.
  Wersja 2 na prośbę właściciela: niska (ok. 25 mm), o połowę mniej plastiku, odsłonięte zaciski, I2C, listwy przy ESP i bateria, 2 przyciski, 4 krzyżyki co 80 mm.
  Zaciski przekaźników są w niej odkryte, więc tylko do 24 V: zasilanie rekuperatora (przekaźnik 6) przez osobny stycznik w swojej obudowie.
  Cztery małe obudówki na zatrzask (C3 OLED, S2 Mini, T-Display, ESP32 DevKit), wymiary ze zdjęć, jeszcze przed wydrukiem.
  Kreator obudowy z 6 obudowami na gałęzi `kreator-obudow`; na stronę po przymiarce.
- **24.12, po południu.** Strona: 31 nowych zdjęć właściciela przejrzanych, nowe zdjęcia C3, S2 Mini, D1 R1, T-Display, KC868-A6, Wemosa z OLED i tyłu 4,3".
  Nowe części na stronie płytek: czujniki i dodatki (433 MHz, PCA9685, BMP280, LCD 20x4, DHT22, DS18B20, PCF8575) oraz baterie i głośniki.
  Kolumna z pamięcią Flash / PSRAM w tabeli płytek; odczyty zebrane z obu komputerów, bez odczytu został tylko KC868-A16.
  Przejrzane wszystkie zdjęcia płytek na dysku właściciela pod kątem adresów IP.
  Wemos D1 R1: program z 0.1.1 na 0.3.0, 5 minut bez restartów, 14 modułów w sieci. T-Display ma Miernik 0.04 (najnowszy).
  Próba snu 0.46: PogPraca zasnęła po godzinie, prąd ok. 240, potem 125-155, przed snem ok. 120 mA. Mobilna1 nie zasnęła przez 75 minut, bo właściciel jej używał (dotknięcie liczy czas od nowa); jej sen jeszcze do sprawdzenia.
  3,5" rezystancyjny: 0.38 na 0.46 przez Wi-Fi, 5 minut bez restartu i błędów, 15 modułów w sieci, najmniej wolnego RAM 41 kB; obraz potwierdza właściciel.
  Strona: nowa podstrona „Wiedza” (PL i EN), 23 wpisy z oznaczeniem pewności, pamięć płytek, wyszukiwarka oraz wersja dla asystentów AI. Źródło: `strona/wiedza.json` na `main`.
  Druk 3D: obudówka Wemosa D1 mini z OLED (40,1 x 31,6 x 18,3 mm) i podstawka z regulacją kąta pod ekrany 2,8" i 3,5" (śruba M3 x 25). Doszły obudowy NodeMCU v3 i Wemosa D1 R1. Kreator obudowy z 10 projektami jest na stronie (menu „Obudowy”), wszystko z dopiskiem „jeszcze nietestowana w praktyce”.
  T-Display: Miernik 0.04 zamieniony na czujniki 0.4.1 (po USB): 5 minut bez restartów, 18 modułów w sieci. Wcześniej ekran nie wstawał, ruszył po resecie przez USB; przyczyna nieznana, mógł po prostu spać.
  4,3" 43.07: miernik baterii na złączu nr 9 (IO26 / IO27), czeka na przylutowanie INA219.
  v0.47 (gałąź `v0.47`, jeszcze nie na modułach): ekran także po angielsku, wybór w Ustawieniach (Ekran, „Jezyk / Language”). Około 1400 napisów w tabeli
  we flashu: na 2,8" i 3,5" rezystancyjnym +41 kB flasha, +144 B RAM. Gry po angielsku obejrzane w symulatorze, reszta ekranów do obejrzenia na module.
  Turkus: 0.45 na 0.46 przez Wi-Fi o 15:13, 5 minut bez restartu i błędów, 23 ustawienia bez zmian, najmniej wolnego RAM 71 kB.
  Obudowa KC868-A6 wersja 3, po przymiarce wydruku przez właściciela: pokrywa niższa o 4,5 mm (całość ok. 20 mm), ekranik na wierzchu, w pokrywie tylko otwór na jego złącze,
  klapka na baterię CR1220, ścianki pokrywy odsunięte o 1 mm od złączy we/wy i zasilania, otwory na 4 kondensatory. Jeszcze bez wydruku.
  Zmierzone, co zajmuje flash na 2,8" (zestawienie i pomysły na oszczędności: `materialy/pamiec-flash.md`); odchudzania na razie nie robimy.
  Obudowy light: cienkie wersje tuż przy płytce do 14 płytek (małe na zatrzask, 2,8", 3,5" rezyst. i 7" ramka z plecami na wkręty M3 x 12, 4,3" ramka wokół szyby,
  3,5" pojemn. same plecy, KC868-A6 i A16 niska wanienka z otwartą górą). W kreatorze doszedł montaż „Mobilna, light”. Jeszcze bez wydruku.
  Do obudów light doszły uchwyty ścienne (15, krzyżyki i zatrzaski, ok. 4 mm od ściany) i podstawki z regulacją kąta 5–65° do wersji z ekranem (9, trzy rozmiary stopy, śruba M3 x 25).
  4,3" ma też uchwyt i podstawkę do wersji w fabrycznej obudowie. Jeszcze bez wydruku; pierwsze małe obudówki light są w druku.
  v0.48 (gałąź `v0.48`): moduł z miernikiem sam poznaje pojemność, opór i krzywą swojej baterii, historia cykli bez krótkich podłączeń i odporna na restart i sen,
  test baterii i test ładowarki. Nauka sprawdzona na symulowanym ogniwie 2600 mAh (wynik 2533 po pierwszym pełnym cyklu), na prawdziwej baterii jeszcze nie.
  Doszedł zasięg Wi-Fi pod antenką (24 h, 3 i 7 dni, wnioski i rada), wykresy baterii i Wi-Fi, które nie giną po restarcie, i wykresy na cały ekran. Obejrzane w symulatorze, na modułach jeszcze nie.
  Notatki stacjonarki z problemami i rozwiązaniami z 24.12 scalone do `main` i `v0.48` (`problemy-i-rozwiazania.md`).
  Na stronie doszły instrukcje krok po kroku do 14 modułów (polski, angielski, do druku); dane w `strona/instrukcje.json`, przy zmianie pinu poprawić też tam.
  0.48 na Mobilna1: 5 minut bez błędów, najmniej wolnego RAM 41 kB. Turkus po udanym wgraniu (19:21) nie wrócił do sieci, najpewniej przez powerbank, który odcina prąd przy małym poborze; potwierdzi to ponowne uruchomienie.
  W instrukcjach na stronie są też obudowy każdej płytki ze zdjęciem i plikami STL.
  Turkus obudzony o 21:09 ma 0.46: wgrana 0.48 nie została zatwierdzona (najpewniej powerbank odciął prąd w pierwszej minucie) i płytka wróciła do poprzedniej wersji. 2 minuty bez błędów.
  v0.49 (gałąź `v0.49`): moduły, które nie prowadzą kotła, nie mają na razie jego sterownika ani angielskiego (73 kB flash i ok. 4 kB RAM mniej); oba wracają jedną linią w pliku modułu.
  "Dom z daleka": moduł noszony ze sobą pokazuje przez internet z telefonu wybrane odczyty z Home Assistanta i ma kilka przycisków (integracja `narzedzia/ha/custom_components/bociek_dom`).
  Integracja sprawdzona na prawdziwym Home Assistancie w teście, czytanie odpowiedzi na komputerze; prawdziwe połączenie https z modułu jeszcze nie.
  v0.50 (gałąź `awaryjny`): program awaryjny z ekranem (powód, naprawa, stan, testy) i podział pamięci z 2,5 MB na program główny zamiast 1,75 MB.
  Przećwiczone w emulatorze: zmiana podziału przez sieć, przerwane wgrywanie, zepsuta wersja, brak prądu, wgranie przez stronę; ustawienia zostają. Pierwsza prawdziwa próba na Mobilna1.
  0.49 na Mobilna1 i Turkusie bez błędów; "Dom z daleka" połączył się przez https z prawdziwej płytki, najmniej wolnego RAM 33 kB.
  v0.51: na Mobilna1 wracają angielski i sterownik kotła; "Dom z daleka" wznawia połączenie https (emulator: 0,1 s zamiast 2,5 s, ok. 5 kB RAM mniej).
  Poprawiony zwykły podział pamięci: moduły bez programu awaryjnego przez chwilę się nie kompilowały. Instrukcje do nowości: `materialy/instrukcje/nowosci-0.51.md`.
  Pakiet diagnostyczny na karcie SD (bez haseł, nazwy zamazane). Zamazywanie sprawdzone testem, na module jeszcze nie.
  Program awaryjny uruchomił się pierwszy raz na prawdziwej płytce (Mobilna1). Przycisk "Tryb awaryjny" i powrót też działają.
  v0.52: wykresy baterii i Wi-Fi oraz historia czujników z 30 dni, dziennik ze 128 wpisami; wykresy zeszły z RAM do flasha. Na Mobilna1 bez błędów, wykresy przeniosły się raz i zostały po restarcie. Najmniej wolnego RAM 36 kB (0.51: 38 kB), czyli zysku na razie nie widać.
  Program awaryjny 1.1: bateria, zasięg z wykresem, sieci w okolicy, test połączenia i aktualizacja samego siebie przez Wi-Fi. Sprawdzone w emulatorze (także brak prądu w połowie przepisywania); na płytce jeszcze nie.
  v0.54: pilot do radia przez Home Assistanta i pełny test poboru prądu z podziałem na części, na końcu z prawdziwym głębokim snem. Logika sprawdzona testem, na module jeszcze nie.
  0.54 na Mobilna1: 5 minut bez błędów i restartów, najmniej wolnego RAM 41 kB. Pilot radia i test poboru czekają na próbę.
  Portal (gałąź `portal`): serwer kont 0.1.0 z panelem użytkownika, administratora i statystykami, portal domowy 0.4.0 łączy się z nim kodem. Sprawdzone na jednym komputerze, nic nie jest wystawione.
  Próba portalu na SERV: konta 0.2.1 i portal domowy 0.5.1, 16 z 16 modułów na koncie, bez błędów. Doszły aktualizacje zlecane z konta po zgodzie włączanej w domu (bez kotła i rekuperacji); prawdziwego wgrania z konta jeszcze nie było.
  Strona główna odświeżona (PL i EN): mocne strony, prosty początek z jedną płytką, ekrany trybu awaryjnego i nowości w testach.
  Zgłoszenie: brak wykresu ciśnienia i znikające wykresy rekuperatora. Przyczyna: kafelek ciśnienia nie miał wykresu, a 7 dni temperatur było tylko w RAM. Poprawka w 0.55 i rekuperatorach 0.2.2 / 0.3.1 / 0.6.4, sprawdzona testem i kompilacją, na płytce jeszcze nie.
  Strona i instrukcje: ekrany domowników, PIN-u, własnych przycisków, gier, rankingu i wykresów (PL i EN).
  Portal domowy 0.6.0 (gałąź `portal`): powiadomienia na telefon przez webhook Home Assistanta, gdy moduł zniknie na 10 minut, wróci albo ma ostrzeżenie. Sprawdzone testami i w przeglądarce, z prawdziwym HA jeszcze nie.
  0.55 na Mobilna1: bez błędów i restartów, najmniej wolnego RAM 41 kB (35 kB chwilowo przy zrzutach); kafelek ciśnienia otwiera wykres i czeka na dane.
  Rekuperator w domu sam się restartuje (24/25.12 ok. 0:32 i 0:49). Do wersji 0.2.2 doszła "Przyczyna restartu"; wgranie na rekuperator i PogPiwnica zlecone.
  25.12: rekuperator zapisał przyczynę restartu: spadek napięcia (ok. 1:12). To kieruje na zasilacz, przewód albo zakłócenia od przekaźników, nie na program; obserwacja z 0.2.3 trwa.
  PogPiwnica 0.33 -> 0.55: 5 minut bez błędów, najmniej wolnego RAM 47 kB, wykres ciśnienia rekuperatora się wypełnia. Moduł 7": pełna kopia pamięci przed wgraniem, sprawdzona.
  0.55 wgrane przez Wi-Fi na 4,3", dwa 3,5" (ESP32-S3), 7" i cztery moduły 2,8": po 5 minut bez błędów i restartów, ustawienia zostały. Poza siecią: 3,5" rezyst., Turkus, PogPraca. Kocioł na końcu.
  Portal domowy 0.7.0 i konta 0.3.0 (gałąź `portal`): polski i angielski, wybór według przeglądarki albo przyciskiem. Sprawdzone testami i w przeglądarce.
  Przygotowane wydanie 0.55 (gałąź `wydanie-055`, plan w `materialy/wydanie-0.55.md`): połączone z `main`, testy logiki przechodzą. Czeka na wgrania i zgodę użytkownika.
  25.12 rano: wydanie stabilne `v2026.12.25` (2,8", 4,3" i 7" 0.55) po zgodzie użytkownika; wszystkie płytki 0.55 w kanale testowym. 7" obejrzane przez użytkownika: bez pasków.
  Noc bez samoczynnych restartów na 9 z 10 modułów; jeden 3,5" (ESP32-S3) zniknął z sieci po 2:21. Rekuperator restartuje się ze spadku napięcia także wyłączony. Kocioł jeszcze na 0.33.
  Aktualizacja publicznej 0.33 do 0.55 sprawdzona na dwóch płytkach 2,8": raz z panelu WWW, raz automatycznie po restarcie. Do poprawy: ponawianie nieudanej próby, przycisk aktualizacji na ekranie (`pomysly.md`).
  Doszedł trzeci komputer do wgrywania (laptop, ESPHome 2026.11.3).
  0.56 (kanał testowy): aktualizacja z ekranu Info i ponawianie nieudanych prób. Testy i kompilacja dobre, na płytce jeszcze nie sprawdzona.
  Wersja publiczna modułu przenośnego (`28p`, kanał testowy) i program awaryjny 1.2, który sam pobiera program ze strony. W emulatorze: brak strony, zerwane pobieranie, zła suma, ponowienie i udane pobranie.
  Mobilna1 dostała kablem wersję publiczną przenośną 0.56: start bez błędów, motyw i ustawienia zostały, najmniej wolnego RAM 40 kB. Wi-Fi dodane przez WPS, ekran Info sprawdził wersję na stronie. Samodzielna aktualizacja przez tryb awaryjny czeka na 0.57.
  Publiczny moduł 2,8" w pracy: po naciśnięciu "Sprawdź aktualizację" sam pobrał 0.56 i wstał po ok. 45 s. Wcześniej jej nie widział, bo uruchomił się kilka minut przed publikacją, a pyta co 6 godzin.
  Moduł przenośny: pierwsza aktualizacja ze strony na prawdziwej płytce (0.56 -> 0.57, zlecona na ekranie Info, przez tryb awaryjny) udana; motyw i Wi-Fi zostały (sprawdził użytkownik).
  Ten sam moduł po włączeniu zasilania sam przeszedł z 0.57 na 0.58, bez dotykania ekranu (potwierdził użytkownik).
  Bociek w pracy: 0.56 -> 0.58 po "Sprawdź aktualizację". Instrukcje nowości są na stronie ("Więcej możliwości").
  0.59: osobny zapis Wi-Fi z ESPHome znika tylko wtedy, gdy to ta sama sieć i lista jest już we flashu (test_sieci.cpp). Wgrane na kocioł 27.12 o 3:04 (wcześniej 0.60): ustawienia, liczniki i 142 encje bez zmian, RAM 43 kB (min 29). Czujnik jeszcze niepodłączony.
  0.57 w kanale testowym: sieć Wi-Fi podana telefonem zostaje na liście modułu. Do zrobienia: czytelny komunikat o pełnej karcie SD (dziś: "No such file or directory").
  Kocioł: 0.55 działała 10,5 h bez restartu, liczniki się zgadzają (od rana 9,09 kg). 25.12 o 17:41 wgrana 0.60 (zasobnik schodzi na minus):
  po 5 min bez błędów, RAM 48 kB (minimum 23), 49 ustawień bez zmian. Samego minusa jeszcze nie widziano, podajnik wtedy nie ruszył.
  Bociek domowy (…42664c): użytkownik zainstalował sam przez stronę wersję przenośną 0.59 (tryb awaryjny, kanał testowy) – drugi moduł z tym podziałem.
  Żaden moduł nie jest już w kanale stabilnym, więc samodzielne przejście 0.55 → następna stabilna zostaje niesprawdzone.
  25.12 domowy Bociek dostał nazwę TestTel (TT). 0.60 wstawiona do kanału testowego: minus w zasobniku, licznik i pasek przy szukaniu Wi-Fi.
  3,5" rezystancyjny: przygotowany program awaryjny (ST7796, dotyk na wspólnym SPI) i 0.60 z pilotem radia w podziale awaryjnym.
  7": radio internetowe przez głośnik na złączu "Speak" (7.04r1). Użytkownik potwierdził: gra, obraz czysty. Piny IO0 / IO17 / IO18, więc czujników na 7" już nie ma.
  Podczas grania zostawało chwilami 3 kB szybkiej pamięci; 7.04 (radio na stałe) przenosi kilka zadań do PSRAM. Wgrana o 20:30: po 2,5 min RAM 58 kB zamiast 32, bez błędów; podczas grania jeszcze niezmierzona.
  Ranking gier: na dużych ekranach wiersze nachodziły na siebie (stały odstęp 17 px przy dwa razy większej czcionce). Odstęp liczy się teraz z wysokości pola;
  sprawdzone testem i na obrazkach 320x240 i 800x480, na płytce jeszcze nie. Wejdzie do następnej wersji.
  Sterownik kota 0.1.0 (`firmware/kot`): trzy serwa i laser, granice serw, cztery rogi pola, obrys, losowa zabawa z limitem czasu. Testy logiki i kompilacja dobre, na płytce niesprawdzony. Sterowanie z modułów z ekranem: następny krok.
  Sterownik kota 0.2.0 (suwaki, granice serw ustawiane ze strony) wgrany wieczorem na płytkę; źródła jeszcze nie w repo. Kalibracja niedokończona, płytka na razie odłączona.
  Przenośny moduł 2,8" (PogPraca) dostał 0.60: ustawienia bez zmian, RAM 60 kB (minimum 30).
- **26.12:** 0.61: monitor sieci Wi-Fi z zapisem na kartę SD i zapis danych każdego wykresu do CSV. Testy logiki (22) i obrazki ekranów dobre, na płytce jeszcze niesprawdzone. Wstawione do kanału testowego.
  0.62: menu na jednej stronie, blokada dotyku (zębatka 2 s), wygaszanie ekranu, radio na liście modułów i jako ekran główny, ustawienia w sześciu działach. Test na LVGL z prawdziwym dotykiem w symulatorze (10 punktów) i obrazki dobre, na płytce jeszcze niesprawdzone. Instrukcje na stronie (Menu → Ustawienia → Pogoda) poprawić razem z następną wersją stabilną: teraz Ustawienia → Siec i pogoda → Pogoda.
  26.12: 0.62 wstawiona do kanału testowego.
  Moduł przenośny 2,8" ma już 0.62 z kanału testowego; blokada dotyku i wygaszanie ekranu działają na płytce (sprawdził użytkownik). Radio na ekranie głównym i działy ustawień: jeszcze bez potwierdzenia.
  0.63: klawisze Wi-Fi i monitora u góry, ekran zostaje na monitorze, przeglądanie zapisanych monitorowań z karty, pewniejszy powrót Wi-Fi, kafle ustawień w kolorze klawiszy. Na 0.62 użytkownik potwierdził: Wi-Fi po monitorowaniu wróciło. 0.63 na płytce jeszcze niesprawdzona.
  0.63 na module przenośnym: podgląd zapisanych monitorowań działa (ponad 40 sieci), ale strony się nie przełączały (`przebuduj` nie znał tego ekranu). Poprawione w 0.64, razem z dwiema kolumnami, kolorami menu i nazwą zalogowanego domownika; Info i Dziennik zdarzeń przeniesione do Ustawienia → Moduł. Powiadamianie modułów o nowej wersji: 0.65.

**Otwarte:** serwa na KC868, test wiadomości, przymiarka obudów, błąd zapisu na SD po starcie (errno 5, na razie ponawiany),
próg 3,2 V na Mobilna1, obrót ekranu i pamięć na 7".
  Tryb awaryjny w praktyce (26.12): aktualizacja modułu przenośnego przerwana utratą Wi-Fi, moduł wszedł w tryb awaryjny, ale nie dało się wybrać innej sieci: lista zostawała na "Szukam". Program awaryjny 1.3: lista sieci, hasło, WPS, własna sieć. Testy logiki i kompilacje dobre (publiczny 979 kB z 1049 kB), na płytce niesprawdzony.
  0.65 z awaryjnym 1.3 do kanału testowego (tylko 28p, pierwsza szybka publikacja): program główny sam aktualizuje awaryjny. Sprawdzone w symulatorze, na płytce jeszcze nie. Powiadamianie modułów o nowej wersji przełożone na 0.66.
  Moduł przenośny po przerwanej aktualizacji sam pobrał program, gdy złapał Wi-Fi (potwierdził użytkownik). Czeka: samoczynna wymiana awaryjnego na 1.3 i łączenie z siecią w trybie awaryjnym.
  Potwierdzone na module przez użytkownika: program główny sam wymienił awaryjny na 1.3, lista sieci w trybie awaryjnym działa. Hasło, WPS i własna sieć jeszcze nie.
  0.66 z awaryjnym 1.4 napisana: pokaz funkcji (17 kroków, ok. 100 s), kto zalogowany na ekranie głównym, jednolite kolory klawiszy, wiadomości o nowej wersji między modułami (wyłączone domyślnie), numer programu awaryjnego. Testy logiki, przebieg pokazu na LVGL w symulatorze i kompilacje (28p, 2,8", 3,5" rezyst.) dobre, na płytce niesprawdzone. Na zwykłej 2,8" i 3,5" zostaje ok. 15 kB flash. Wstawiona do kanału testowego (tylko 28p).
  Sterownik kota 0.2.0 (suwaki, instrukcja na stronie płytki) scalony z gałęzi kot-020, test suwaków dopisany. Kalibracja serw dalej przed nami.
  Podział z programem awaryjnym przygotowany dla pozostałych modułów domowych 2,8" (bez kotła), na życzenie użytkownika. Na płytki jeszcze nie wgrany; pierwsza PogPraca, kablem.
  0.67 na życzenie użytkownika: "Co nowego" (historia 81 wersji na module, opis nowej pokazuje się raz po aktualizacji) i "Sprawdz aktualizacje" od razu w Ustawienia -> Moduł. Testy i obrazki ekranów dobre, na płytce niesprawdzone. Wstawiona do kanału testowego (tylko 28p).
  0.68 (gałąź, niewydane): na Mobilna1 0.66 wymiana awaryjnego na 1.4 nie udała się i bez niego nie dało się wgrać 0.67. Wymiana tylko przy nowym numerze, bezpieczniejsze pobieranie, powód błędu w Dzienniku. Przyczyna na płytce jeszcze nieustalona.
  0.68: przyczyna potwierdzona logiem (mbedTLS -0x7F00, największy blok RAM 16 kB). Dopisany restart w wolnej chwili i pobieranie zaraz po starcie, nowa nazwa opisu na stronie (0.65-0.67 przestaną wymieniać). Symulacja 22/22, kompilacja 28p dobra. Mobilna1 dostanie ją kablem.
  0.68 wstawiona do kanału testowego (tylko 28p).
  Obudowa 7" v2 po przymiarce v1 (zdjęcia użytkownika): ekran 1 mm bliżej ramki, okno 1 mm w lewo i w górę, plecki 2,2 mm, poprawione otwory złączy, SD i BOOT/RST, grubsze wypełnienia między złączami, głośnik od tyłu z rowkiem na przewód, cztery krzyżyki 60 x 60 mm bez osłony. Źródła i STL w materialy/obudowa-7cali-v2, jeszcze niewydrukowana; na stronie dalej v1.
  0.69 (gałąź, na życzenie użytkownika): moduły domowe 2,8" mogą przejść na program ze strony i aktualizować się spoza domu. Pakiet `przeniesienie.yaml` przepisuje sieci, klucze i nazwę do pamięci modułu. Kompilacje dobre, żadna encja modułu PogPraca nie znika. Na płytce jeszcze niesprawdzone, pierwsza będzie PogPraca (kablem).
  0.69 na PogPraca: program przejściowy wgrany kablem, ustawienia bez zmian, sieci i klucze w pamięci modułu. Wstawiona do kanału testowego (tylko 28p); program ze strony na PogPraca jeszcze w drodze.
  PogPraca na programie ze strony 0.69 (kablem, bez kasowania): Wi-Fi i dotychczasowy klucz API działają, 23 ustawienia bez zmian, żadnej encji nie brakuje, moduł widzi 0.69 na stronie. RAM 47 kB zamiast 65, minimum 11 kB, największy blok 19 kB: mały zapas, do obejrzenia. Pierwsza zdalna aktualizacja jeszcze przed nami.
  Mobilna1 po restarcie sama pobrała 0.69 przez Wi-Fi (pierwsza aktualizacja 28p z nową wymianą awaryjnego). PogPraca: "?" przy programie awaryjnym, bo nigdy nie był uruchomiony, a zbudowany był na miejscu (inna suma niż na stronie). Po wejściu przez API jest v1.4; awaryjny połączył się ze stroną, uznał 0.69 za najnowszą i po 10 s wrócił (tak ma być przy powodzie "aktualizacja").
  Do 0.70: mało RAM w programie ze strony (minimum od startu 2 kB na Mobilna1, 11-16 kB na PogPraca), więc 28p bez sterownika kotła (piec_brak.yaml); "?" zamienić na "jest, numer nieznany"; napis "przytrzymaj" przy Tryb awaryjny; kolejne moduły wgrywać plikiem factory pobranym ze strony. PogPraca: błąd zapisu na SD.
- **0.70 (26.12 wieczorem):** 28p bez sterownika kotła (stały RAM 85,1 -> 80,6 kB, plik mniejszy o 30 kB, do tego ok. 60 encji mniej), aktualizacja na baterii: próg 3,4 V z możliwością wymuszenia,
  numer awaryjnego "nieznany"/"brak", poprawka wejścia w tryb awaryjny z Home Assistanta, program awaryjny 1.5. Testy logiki i obrazki ekranu OK, kompilacje 28p i PogPraca OK; na płytce jeszcze nie sprawdzone.
- **27.12 w nocy:** strona: opis pamięci (RAM, PSRAM, Flash, FRAM, SD), aktualne statusy płytek i plany. **0.71 (gałąź, niewydane):** termopara spalin MAX6675 dla kotła na wolnych liniach ekspandera
  (P15 = SCK, P16 = CS, P17 = SO), włączana w ustawieniach. Test z udawanym ekspanderem 20/20, impulsy podajnika nie giną. Program przy kotle kompiluje się teraz z `kociol28.yaml`. Wgrane na kocioł 27.12 o 3:04 (wcześniej 0.60): ustawienia, liczniki i 142 encje bez zmian, RAM 43 kB (min 29). Termopara podłączona ok. 3:26: moduł czyta ją poprawnie, 37,0–37,25 °C przez minutę (13 z 13 odczytów), ekspander i ustawienia bez zmian. Do sprawdzenia: wzrost temperatury przy pracy kotła i licznik podajnika z włączoną termoparą. KC868-A6 0.2.3: wszystkie DHT22 w gnieździe nRF24L01 (CS, CLK, MOSI, MISO), serwa tylko na PCA9685; wgrane 27.12 ok. 4:55, 3 min bez kolejnego restartu, ustawienia bez zmian; odczyt DHT jeszcze niesprawdzony (czujniki niepodłączone).
- **27.12 rano, 0.72 (gałąź, niewydane):** pytanie przy "Dodaj zaladunek" (był pusty / do reszty / odejmij od zasypu) z nową porcją do potwierdzenia, cztery ekrany kotła: Wegiel, Spalanie, Porcja, Popiol. Test zasypu 15/15, obrazki ekranów i klikanie w symulacji OK. Na płytce jeszcze niesprawdzone.
  Kocioł przed 0.72: użytkownik poprawił zasyp (25 kg) i porcję (31,0 g) z ekranu. Ekspander gubił się na chwilę podczas klikania i odzywał się pod innymi adresami (0x21, 0x27), linie SDA i SCL w spoczynku: podejrzany styk przewodów. Tak samo było o 2:53, przed 0.71.
  0.72 wgrana na kocioł 27.12 ok. 6:29 przez Wi-Fi: po 5 min 142 encje, zasobnik i liczniki bez strat, porcja 31,0 g, MAX6675 i ekspander działają, RAM 40 kB (min 28). Minimum RAM do sprawdzenia po kilku godzinach (0.71 spadła do 13 kB). Ekrany i pytanie przy zasypie obejrzy użytkownik.
  KC868-A6 27.12 rano: BMP180 podłączony i rozpoznany bez zmian w programie (995 hPa, 23,9 °C). 0.2.4: dziewięć stron OLED, test przekaźników (domyślnie tylko 4 i 5) i serw z przycisku; test logiki i podgląd stron OK, na płytce jeszcze niesprawdzone.
  KC868-A6 0.2.4 wgrana ok. 7:08 przez Wi-Fi: 4 min bez kolejnego restartu, BMP180 i PCA9685 widoczne, RAM 151 kB; strony OLED i testy z przycisku czekają na sprawdzenie palcem.
  Zlecone: domowe 2,8" (bez kotła) na 0.70 z programem awaryjnym przez Wi-Fi, najpierw jeden moduł na próbę.
  0.70 z programem awaryjnym na modułach domowych 27.12, 7:36-8:34: pog-ST7789, Samochód, PogPiwnica, Rybki i Webasto (zmiana podziału przez Wi-Fi), Turkus (miał już awaryjny), PogPraca ze strony. Wszystkie wstały, RAM 55-96 kB. Samochód i Webasto straciły zapisane ustawienia i historię (licznik startów od 1), prawdopodobnie przez inne położenie pamięci ustawień; motyw i przełączniki przywrócone. Dopisane sprawdzenie przed zmianą podziału. Czekają Czarny i MiniW.
- **27.12 po południu:** A6: losowe ruchy serw, brak BMP180 i fałszywe wejście 1 powodował odłączony GND modułu PCA9685 (ok. 20 błędów I2C/s), po podłączeniu 0 błędów. Pomysły z podobnych projektów i OpenTherm do rekuperatora w `pomysly.md`.
  **0.73 (kanał testowy, tylko 28p):** pole „Nazwa modułu” w panelu WWW i HA oraz nazwa z siecią Wi-Fi do wpisania na stronie przed instalacją. Zapis zgodny co do bajtu z generatorem ESP-IDF, testy logiki 16/16, formularz sprawdzony w przeglądarce (PL i EN), w QEMU program przejął sieć (przejęcie nazwy tylko w teście logiki, symulator nie ma radia i kończy start wcześniej). Kompilacje: 28p, PogPraca, kocioł, publiczna 2,8" (ok. 5 kB wolnego). Na płytce jeszcze niesprawdzone.
- **27.12 wieczorem:** OpenTherm do rekuperatora: schemat i lista połączeń adaptera (`opentherm-adapter/`) z częściami, które są pod ręką, oraz program próbny na Wemos D1 mini (tylko odczyt). Test logiki 626/626, w tym 2000 ramek z przesuniętymi zboczami. Na płytce i z rekuperatorem jeszcze niesprawdzone.

- **OpenTherm 0.2.0 na Wemosie z OLED-em:** ekran 64×48 pokazuje kolejne wartości co 2 s, adapter przeniesiony na D5 (nadawanie) i D6 (odbiór), bo OLED zajmuje D1 i D2. Mostek z czterech 1N4007. Po wgraniu przez Wi-Fi płytka zamilkła i pomógł dopiero RESET; możliwa przyczyna to znana cecha ESP8266 (pierwszy restart po wgraniu kablem), niepotwierdzone. Obraz na OLED-zie i odbiór z rekuperatora jeszcze niesprawdzone.
- **Próba GPS (27.12 późnym wieczorem):** osobny program `firmware/gps` na Mobilna1: moduł NEO-6M na CN1 (TX na IO27), sam szuka pinu i prędkości, ekrany Dane, Satelity, Surowe, Wyjdź. Wgrywany przez stronę trybu awaryjnego, wyjście wraca do trybu awaryjnego, który pobiera zwykły program. Test logiki 24/24, w QEMU start, odczyt i wyjście OK. Na płytce jeszcze niesprawdzony.
- **Adapter OpenTherm:** użytkownik zlutował i poprawił (przewód VB−, U1 od spodu), podłączył do Wemosa. Pomiary i rekuperator rano.
- **28.12 w nocy, 0.74 (gałąź, niewydane):** próbny program GPS działa na Mobilna1 (potwierdził użytkownik), więc GPS wszedł do wspólnego programu: jazda, liczniki, satelity, trasa GPX na SD, zegar z satelitów,
  samodzielne rozpoznawanie GPS albo DHT na pinie. Test logiki 49/49, klikanie ekranów i przełączanie pinu w symulacji OK, kompilacje dobre. Na płytce 0.74 jeszcze niesprawdzona.
  Pomysły do uzgodnienia: zwalnianie RAM-u, linia K w samochodzie i napisy w zegarach.
- **28.12 w nocy, 0.75 (gałąź, niewydane):** „Gdzie zaparkowałem” (strzałka i odległość), trasy na własny komputer po wpisaniu kodu (test z prawdziwym odbiornikiem 21/21), próbny start i Pokaz w emulatorze przed publikacją.
- **28.12 w nocy, logo i RAM:** nowe logo na stronie, w podglądzie linku, w Pokazie i na ekranie Info (`narzedzia/logo.py`). Pomiary RAM w emulatorze: jeden rdzeń daje +16 kB, `sram1_as_iram` odrzucone; tabela i kolejność w `pomysly.md`. Zbieranie prawdziwych ekranów na stronę (`narzedzia/pokaz_www`) trwa.
  W emulatorze wyszło, że poza radiem brakuje też ADC (odczyt światła czekał bez końca), stąd znacznik `proba`. Na płytce niesprawdzone.
- **28.12 w nocy, 0.76 (gałąź, niewydane):** zbieranie ekranów w emulatorze wykryło błąd obecny od 22.12: po zamknięciu ekranu Rekuperacja `rek_http.h` pisał po zwolnionej pamięci i moduł mógł się uruchomić od nowa.
  Po poprawce 256 przejść bez awarii (wcześniej 2-5). Spis ustawień tworzony na żądanie i rekuperator pytany tylko przy otwartym ekranie: wolny RAM większy o 4-5 kB w stosunku do 0.75 (te same ekrany w emulatorze). Info pokazuje całe wartości. Na płytce niesprawdzone.
- **28.12 w nocy, 0.77 (gałąź, niewydane):** 0.76 w kanale testowym. BMP280/BME280: moduł sam znajduje czujnik, temperatura i wilgotność na wolnym miejscu po DHT22, osobno ciśnienie z kierunkiem zmian, wykresem do 30 dni, zapisem na SD i encją HA.
  Testy: przeliczenia 9/9, szukanie i gubienie czujnika 21/21 na udawanej magistrali, start i Pokaz w emulatorze, obrazki ekranów z podstawionymi danymi. Kompilacje 28p, PogPraca i publiczna 2,8" dobre. Koszt: ok. 8 kB flasha i 0,3 kB stałego RAM-u. Z prawdziwym czujnikiem niesprawdzone.
  Próba na Mobilna1 (wgrane kablem): 5 minut bez restartu i błędów programu, Wi-Fi, API, karta SD i miernik baterii działają, encja „Ciśnienie” jest (pusta, bo czujnik niepodłączony). Wolny RAM 47–56 kB, najmniej 20 kB.
- **28.12, 0.77 w kanale testowym; 0.78 (gałąź, niewydane):** ponowne szukanie porównuje wynik z zapisaną listą (`lista_urz.h`, test 14/14): „Wszystko OK”, nowe czekają na Dodaj, milczące zostają jako „nie odpowiada”.
  Pierwsze sprawdzenie aktualizacji 90 s po starcie i w spokojnej chwili (`nowosci.h`, test 19/19), zużycie RAM-u trafia do logu. Decyzje właściciela: jeden rdzeń, encje HA i przebudowa ekranu głównego odłożone.
  Pomyłka: plik 0.77 wgrany w nocy kablem na Mobilna1 miał adres kanału stabilnego, więc sam by się nie aktualizował; lokalny skrypt budowy poprawiony.
  Strona: Bociek w przeglądarce (prawdziwe ekrany 0.77 do klikania, PL i EN) opublikowany. Próba 0.78 na Mobilna1 czeka: płytka była odłączona od USB. Publiczna 2,8" ma już tylko 400 B wolnego flasha.
- **28.12, rekuperator na OpenTherm:** adapter i odczyt działają bez błędów (0.3.0 na Wemosie). Biegi 2 i 3 rekuperator przyjął, ale przepływ został 70 / 70 m³/h, więc sterowanie jest niepotwierdzone.
  0.4.0: Wemos widoczny w sieci modułów jako „Brink OpenTherm”, bez restartów; program dla ESP32 z DHT skompilowany, niewgrany. CYD pokazał kod 3: według instrukcji to najpewniej C3, duży opór nawiewu
  (ok. 87 Pa wobec 22 Pa na wywiewie); 0.4.1 nie nazywa tego usterką. Pomiar przed czyszczeniem filtra czerpni zlecony.
- **28.12, 0.78 w kanale testowym** (decyzja właściciela). Na płytce niesprawdzona: przeszła testy logiki, kompilacje i start w emulatorze.
- **28.12, 0.79 (gałąź, niewydane):** ekran Parametry rekuperatora i pakiet od Wemosa / ESP32 (0.4.2). Obejrzany w emulatorze po polsku i angielsku; na płytce niesprawdzony. Doszły wykresy ciśnień w kanałach i przepływu z 7 dni. Pomiar ciśnień z filtrem na czerpni zapisany (88 / 22 Pa przy 69 / 70 m³/h).
- 28.12, po południu: 0.79 wydana do testów (tylko 28p). Emulator: start i cały Pokaz bez awarii; na płytce i z prawdziwymi danymi OpenTherm niesprawdzona.
- 28.12: ekran Parametry (0.79) sprawdzony na Mobilna1 z prawdziwymi danymi. Adapter OpenTherm przepięty na ESP32, działa (na początku luźna masa). Czujniki 0.4.5: poprawiony chwilowy fałszywy błąd połączenia (zegary ESPHome i esp_timer różnią się o 1 ms).
- 28.12, po południu i wieczorem: próba filtrów (czujniki 0.4.6: biegi 70 / 100 / 150 m³/h). Opór nawiewu robił filtr w rekuperatorze, nie kanały; po zamianie filtrów miejscami kod 3 zniknął. Godzina suszenia nic nie dała, potrzebny nowy komplet.
  0.4.7: próba nad- i podciśnienia (I1), wgrana, próby odłożone, zapis I1 do rekuperatora niesprawdzony. 0.4.9: moc z miernika w HA; biegi 1 / 2 / 3 biorą 25 / 55 / 127 W. Strona modułu nadal często zrywa połączenie, przyczyna nieznana.
- 28.12, wieczorem: czujniki 0.5.0 (rekuperator ESP32): cicha noc (bieg 1 z wydatkiem 50-70 m3/h w wybranych godzinach) i godziny harmonogramu jednym wierszem. Testy 97425/97425, 79/79 i 31/31, kompilacja dobra.
- 28.12, wieczorem: decyzja właściciela: zamiast cichej nocy (0.5.0) 5 biegów 40 / 70 / 100 / 130 / 160 m3/h. Czujniki 0.6.1 (także CO2, hałas, temperatura i wilgotność pokoju z HA) i moduły 0.80 (klawisze biegów, CO2 na ekranie Rekuperacja). Testy logiki i kompilacje dobre, 0.80 sprawdzone w emulatorze i wstawione do kanału testowego (28p). Czujniki 0.6.1 na rekuperatorze: przy zadanych 40 m3/h przepływ zostaje 69; zapis powietrza ruszył o 18:39. `narzedzia/zapis_powietrza.py` zapisuje co minutę powietrze i bieg.
- 28.12, ok. 19:15-19:40: moduł 7" z 0.60 na 0.80 przez Wi-Fi; właściciel potwierdził klawisze biegów i CO2 na ekranie. Mobilna1 nie sterowała biegami, bo nie ma klucza synchronizacji. 0.81: klucz do skopiowania w przeglądarce i komunikat o braku klucza; strona sprawdzona w przeglądarce, ekran w emulatorze, na płytce jeszcze nie. Zdalny zrzut wieszał 7" (strażnik), poprawka w 0.81 do sprawdzenia.
- 28.12, wieczorem: 0.81 za zgodą właściciela do kanału testowego (28p) i na moduł 7". Na 7" 0.81-7.04 od 19:42: 4 minuty bez dodatkowych restartów i błędów, RAM 62 kB. Po każdym OTA na 7" „Przyczyna startu” to watchdog, bez śladu awarii w logu; powód nieznany.
- 28.12, wieczorem: 0.82 (pytanie „Aktualizować?” z klawiszem „Później”, klucz ze spacją też działa) i program awaryjny 1.6 (pasek zasięgu i baterii z ostatniej godziny na ekranach). Testy logiki dobre, ekrany obejrzane na obrazkach i w emulatorze; na płytce jeszcze nie. Awaryjny w emulatorze sprawdzony tylko bez Wi-Fi (emulator nie ma radia; 1.5 zatrzymuje się w nim tak samo). Klucz z 7" na Mobilna1 nadal sprawia kłopot, propozycja łączenia modułów na ekranach zapisana w pomysłach.
- 28.12, wieczorem: 0.83 według szkicu zatwierdzonego przez właściciela: układ i nazwy kafelków obok zegara oraz raport z pracy czujników. Test logiki 29/29, ekrany obejrzane w emulatorze po polsku i angielsku (na zmyślonych danych); na płytce i z prawdziwymi czujnikami niesprawdzone.
- 28.12, późnym wieczorem: 0.83 razem z 0.82 i programem awaryjnym 1.6 za zgodą właściciela do kanału testowego (tylko 28p).
- 28.12: Mobilna1 zaktualizowała się do 0.83, właściciel potwierdził działanie kafelków. Na gałęzi 0.84: zasobnik kotła 250 kg i nowe klawisze zasypu (kocioł jeszcze nie wgrany).
- 28.12, noc: 0.84, uniwersalny licznik (impulsy, czas, wtrysk, godziny; dwa naraz, kalibracja, tankowanie, wykres, kafelek). Test logiki 45/45, ekrany obejrzane w emulatorze na zmyślonych impulsach. Prawdziwy sygnał na IO35 i na ekspanderze niesprawdzony.
- 28.12, noc: na Mobilna1 (0.83) wklejony klucz się nie zapisał, a „Adres domu: brak” nic nie otwierał. W 0.84 formularz klucza na `/klucz` z potwierdzeniem i wyjaśnienie adresu domu. Strona sprawdzona w przeglądarce, zapis na płytce jeszcze nie.
- 28.12, noc: 0.84 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na Mobilna1: klucz przez /klucz, licznik na IO35, RAM.
- 29.12, rano: rekuperator od 28.12 20:15 nie odsyła odpowiedzi OpenTherm do ESP32 (pewnie przewód odbioru), ale biegi przyjmuje; właściciel włączył bieg 2 z Home Assistanta. Od 21:11 do rana stał (wyłączony na 7"), CO2 rano ok. 2200 ppm.
- 29.12: przygotowany program KC868-A6 0.3.0 z OpenTherm w gnieździe Serial (IO12 nadawanie, IO13 odbiór). Kompilacja i test ekranów, na płytce niesprawdzony.
- 29.12, ok. 23:58: KC868-A6 0.3.0 wgrany przez Wi-Fi. Wstał, BMP180 i PCA9685 działają, wolny RAM 144 kB (min 93). Adapter OpenTherm jeszcze niepodłączony („Cisza na linii”).
- 30.12, ok. 1:08-1:30: moduł kotła przez Wi-Fi z 0.72 na 0.84 z programem awaryjnym 1.7 i własnym podziałem pamięci. Ustawienia, historia i liczniki zostały, zasobnik 250 kg, ekspander i czujniki czytają. Wolny RAM po kilku minutach 44 kB (min 29).
- 30.12: na gałęzi 0.85, miernik INA219 / INA3221 na złączu CN1 z zamienionymi przewodami (program główny i awaryjny). Testy na komputerze, na płytce niesprawdzone.
- 30.12, noc: 0.85 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na Arturze: INA3221 na CN1 (0.84 jej tam nie czytała).
- 30.12, noc: 0.86 na gałęzi, miernik prądu z INA219 / INA3221 w liczniku (Ah i Wh, statystyki, test z etapami, zapis na kartę) według układu zatwierdzonego przez właściciela. Testy na komputerze i ekrany w emulatorze, na płytce niesprawdzone.
- 30.12, 1:42: kocioł na 0.84 zrestartował się z braku pamięci przy ekranie spalania (najmniej 5 kB wolnego), ustawienia i dane zostały. Na gałęzi 0.86 brak pamięci na wykres pomija odświeżenie; przyczyna dołka jeszcze szukana.
- 30.12, noc: 0.86 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na płytce: miernik INA na Arturze, test z etapami, zapis na kartę.
- 30.12, ok. 2:34: 0.86 w kanale testowym (28p), pliki sprawdzone.
- 30.12, 2:16: test poboru 35r przez INA3221 innego modułu, jeden przebieg, 35 s na etap (ok. 4,25 V): ekran 100% 360 mA, 50% 160, 10% 125, zgaszony 127, wyświetlacz uśpiony 110, Wi-Fi wysyła 225, oszczędne Wi-Fi 99, bez Wi-Fi 88, procesor zajęty 146, lekki sen 20 (2 próbki).
  Ok. 32 s po zaśnięciu pobór spadł do 0,8 mA i moduł się nie obudził. Najpewniej układ zasilania z przełącznikiem odcina prąd przy małym poborze; na gałęzi krótszy sen, 12 + 16 s. Głęboki sen niezmierzony.
- **30.12, 0.87 (gałąź, kanał testowy):** Licznik i Samochód jako funkcje modułu z własnym ekranem głównym, uporządkowany ekran „Funkcja modułu” (jeden Rekuperator, kocioł w „Co liczymy”), 35r czuwa zamiast spać. Ekrany obejrzane w emulatorze, na płytkach niesprawdzone.
- 30.12: 0.87 w kanale testowym (28p) i na 35r. Na stronę dodana obudowa CYD 2,8" z UPS 2×18650 (`materialy/obudowa-cyd-ups`), jeszcze niesprawdzona wydrukiem.
- **30.12, 0.88 (gałąź):** BMP180 i dwa czujniki ciśnienia naraz, kompas GY-271, żyroskop MPU6050 (ekran „Kompas i przechył”, klawisz w Samochodzie), ciśnienie na ekranach głównych. Przeliczenia sprawdzone testami, ekrany w emulatorze; z prawdziwymi czujnikami niesprawdzone.
- 30.12: 0.88 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na Mobilna1: BMP180 i BMP280 razem, kompas i jego kalibracja.
- 30.12: na Mobilna1 0.88 działa, BMP180 i kompas GY-271 wykryte; BMP280 niewidoczny (kilka sztuk tak samo).
- **30.12, 0.89 (gałąź):** nasłuch CAN przez VP230 (ekran, strona `/can`, zapis na SD ze znacznikami), tylko słucha; dziennik mówi, czemu BMP280 odrzucony, GPS także na IO4 zamiast diody LED. Logika sprawdzona testami, ekran w emulatorze; z prawdziwym VP230 i autem niesprawdzone.
- 30.12: 0.89 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na Mobilna1: VP230 na IO35, GPS na IO4, dziennik przy BMP280.
- **30.12, 0.90 (gałąź):** GPS także na IO35 (złącze P3), bez lutowania, na zmianę z CAN i licznikiem impulsów; dwa kompasy naraz z wyborem i osobną kalibracją. Na płytce niesprawdzone.
- 30.12: rekuperator przełożony na KC868-A6 (OpenTherm działa, .55 odłączony), A6 widoczna dla ekranów. Kolejność czujników według odczytów na postoju i po poprawce właściciela: czerpnia DHT 2, nawiew DHT 1, wyciąg DHT 4, wyrzut DHT 3 (odzysk 79 % na biegu 1). Domyślne czujniki A6 to teraz DHT, nie DS18B20 (wejdzie z następną wersją A6).
- 30.12: 0.90 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na Mobilna1: GPS na IO35, wybór kompasu, VP230.
- 30.12: 0.91 gotowa na gałęzi: klawisz „Podłączone”, wspólna ikona szukania, podpowiedź przy milczącym BMP280, odczyt I2C czeka na wolno rosnącą linię zegara. Emulator bez awarii, na płytce niesprawdzona.
- 30.12: 0.91 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na Mobilna1: ekran „Podłączone” z samym BMP280.
- 30.12: 0.92 na gałęzi: piny karty SD na ekranie „Podłączone”. Wydanie po próbie BMP280.
- **30.12, 0.92 (w kanale testowym):** dotknięcie urządzenia na „Podłączone” pokazuje jego odczyty na żywo; wyświetlacz LCD 20x4 / 16x2 na PCF8574 (cztery strony, podgląd na ekranie) i klawisz „Sprawdz, czy to LCD”, który pyta sterownik o zajętość. Test logiki 16/16 (`narzedzia/test_lcd.cpp`), emulator bez awarii; na płytce niesprawdzone. Do planu: 8 × DHT przez 74HC4051.
- **30.12, 0.93 (gałąź):** LCD 20x4 na M1 rozpoznany i działa przy zasilaniu 3,3 V (potwierdził użytkownik). GPS i Kompas przeniesione z menu do Ustawienia → Czujniki, bateria.
- 30.12, 0.93 (gałąź): wejścia z nazwami na PCF8574, PCF8575 i MCP23017 (rozpoznawane samym odczytem) i czujnik ruchu na IO35, komunikaty na ekranach i w HA, zapalanie ekranu, ostrzeżenie o przekaźnikach przy ekspanderze. Test logiki 19/19, emulator bez awarii, na płytce niesprawdzone.
- 30.12: 0.93 za zgodą właściciela do kanału testowego (tylko 28p). Do sprawdzenia na Mobilna1: czujnik ruchu na IO35 (GPS wyłączony w ustawieniach), rozpoznanie MCP23017, wejścia na ekspanderze.
- **30.12, 0.94 (gałąź, próba 0.93.1):** Ustawienia → „Aktualizacje” z listą zmian przed wgraniem, wyjścia i przekaźniki na ekspanderach, blokada nowego ekspandera do potwierdzenia, spis „Obsługiwane” (22 moduły z podłączeniem), Home Assistant i „Dom z daleka” w dziale „Dom”. Testy wyjść 22/22 i aktualizacji 27/27, emulator bez awarii; na płytce niesprawdzone. Próby od teraz buduje i wgrywa domowy komputer (`narzedzia/proba_m1.py`), bez kanału testowego.
- **30.12, 0.95 (gałąź, próba 0.94.1):** do 8 DHT22 na MCP23017: szukanie jednym klawiszem, lista odczytów, HA. Testy na modelu układu i czujników dobre (co ok. 18 µs), emulator bez awarii; z prawdziwym MCP23017 niesprawdzone. Próba 0.93.1 wgrana na Mobilna1 z domowego komputera przez Wi-Fi.
- **30.12, próba 0.94.2:** na Mobilna1 (0.94.1) szukanie nie znalazło 3 DHT na porcie A zielonego MCP23017; przyczyna jeszcze nieznana. Dodane: dobór tempa do szybkości narastania SDA, druga próba z długim startem (DHT11), wynik szukania na ekranie i w dzienniku. BMP280 na M1 odpowiada pod 0x76 z numerem 0. Przy sprawdzaniu strony zostaje tylko 2 kB RAM (minimum) - do poprawy.
- **30.12, próba 0.94.3:** na M1 z 0.94.2 wszystkie nogi A0-A6 naraz dały bezsensowne przebiegi, port B cisza, więc podejrzany jest szybki odczyt układu, a nie czujniki. Dodany zapis surowych bajtów i stanu nóg do logu (szukanie DHT i ekran Wejścia). Ciśnienie na M1 podaje BMP180; BMP280 (pod 0x76 numer 0 zamiast 0x58) właściciel przepiął na moduł z miernikiem INA, przyczyna nieznana.
- **30.12, strona:** nowa podstrona Moduły i czujniki (czujniki.html, dane w strona/czujniki.json): 11 modułów ze zdjęciami użytkownika, podłączeniem, krokami i schematami, PL i EN. Zrobiona wprost na main, bez wersji próbnych.
- **30.12, próba 0.94.4:** surowe dane z M1 (szukanie po potwierdzeniu, że wejścia A i B działają) pokazały prawdziwe przebiegi dwóch czujników, na A0 i A2. Program je odrzucał: próbki szły co 23,1 µs przy granicy 23, a nasłuch zaczynał się już po odpowiedzi czujnika (40 stanów zamiast 41). Port B i część prób A nie dostawały potwierdzenia przy szybkim zapisie. Teraz: rozpoznawanie bitów działa do ok. 23 µs na próbkę, brak początku nie szkodzi, zapis jest wolniejszy, a nieudany port nie przerywa szukania na drugim. Testy na modelu dobre, na płytce jeszcze niesprawdzone. O 19:43 M1 zrestartował się z powodu błędu programu, przyczyna nieznana.
- **30.12, próba 0.94.5:** z 0.94.4 na M1 szukanie działa (czujnik na A5 rozpoznany za pierwszym razem, próbka co ok. 20 µs, SDA rośnie 0,1 µs, więc podciąganie jest dobre), ale odczyty znikały. Przyczyna w programie: chwila odczytu zapisywana jako `ms | 1` przy parzystym ms wyprzedzała zegar i świeży wynik był od razu kasowany jako starszy niż 5 minut. Poprawione, z testem. Właściciel potwierdził na M1: odczyty już nie znikają.
- **30.12, próba 0.94.6 (RAM):** automatyczne sprawdzenie strony czeka, aż wolne jest 42 kB (po 10 min 37 kB, po 2 h pyta mimo wszystko), bo samo zabiera na chwilę ok. 31 kB. W 28p 4 stałe bufory odbioru Wi-Fi zamiast 6 (ok. 3,2 kB). Test aktualizacji 29/29; na płytce jeszcze niezmierzone. Na M1 do portu B zielonego MCP23017 właściciel podłączył 4 przekaźniki.
- **30.12, próba 0.94.7 (RAM):** ESPHome zaokrągla `buffer_size: 5%` do 1/8 ekranu, więc na 2,8" bufor rysowania zajmował 19,2 kB zamiast 7,7 kB (na 3,5" rezyst. 38 kB zamiast 15 kB). Po starcie program wymienia go na 1/20 ekranu: ok. 11,5 kB RAM więcej na 2,8". Na płytce jeszcze niesprawdzone. W emulatorze ekrany bez zmian. Pomiary na M1: 0.94.5 wolne 23-37 kB, najmniej 1 kB; 0.94.6 wolne 29-49 kB, najmniej 9 kB (sprawdzanie strony zabrało 40 kB). Jeden rdzeń odrzucony przez właściciela.
- **30.12, próba 0.94.8 (RAM):** lista modułów w sieci bierze pamięć dopiero na znaleziony moduł (`lista_miejsc.h`, ok. 200 B na moduł), a nie od razu na 20. Na stałe 3,6 kB mniej (91,9 → 88,3 kB); nadal mieści 20. 0.94.7 wgrana na M1, 3 min po starcie wolne 52 kB. Kompilacje 2,8" z awaryjnym i zwykłej OK; zwykłej zostało tylko 269 B miejsca na program.
- **30.12, koniec zwykłej wersji 2,8"** (decyzja właściciela): w instalatorze i instrukcjach jest tylko 2,8" z programem awaryjnym (28p, nadal kanał testowy). Stare linki prowadzą do niej. Ostatnie pliki zwykłej (stabilna 0.55, testowa 0.64) zostają pod swoimi adresami, żeby moduły, które ją mają, nie dostawały błędów; automat już jej nie kompiluje. Moduły w domu przechodzą na 0.93 z awaryjnym.
- **30.12, 0.94.8 w kanale testowym** (zgoda właściciela): obejmuje 0.94 (Aktualizacje z listą zmian, wyjścia, Obsługiwane) i 8 × DHT na MCP23017. Na M1 15 min bez restartu, wolne 31-52 kB, najmniej 11 kB. Przekaźniki na MCP23017 przełączają się na M1 (właściciel). Niesprawdzone na płytce: lista modułów widziana na ekranie, PCF8574.
- **31.12, 0.94.8 w domu:** Webasto, PogPiwnica, pog-ST7789, Rybki i Samochód mają 0.94.8, ustawienia zgodne, wolne 83-107 kB (o 6-25 kB więcej niż na 0.70). Program kotła się nie kompilował: jego własny czujnik i nowy z ekspandera nazywały się tak samo („DHT 2”). Poprawka: `dht_mcp` w `bme.yaml`, na kotle „DHT ekspander N”.
- **31.12, 3,5" pojemn. na 0.94.8:** program się nie kompilował, bo generator podmieniał `miekkie_i2c.h` wersją dla 4,3" (brak nowej `zegar_`). ESP32-S3 bierze teraz oryginał jak 7"; ta wersja oddaje też piny I2C dotyku w całości. Kompilacja: RAM 152,7 kB, flash 2,25 MB. **4,3" (P4) ma ten sam błąd i do naprawy ma jeszcze szybki odczyt DHT na MCP23017.**
- **31.12, kocioł na 0.94.8:** przerwa ok. 2 min, ustawienia zgodne (48 z 48), 10 min bez restartu, najmniej wolnego RAM 30 kB. 3,5" pojemn. 0.94.8 w kanale testowym (wcześniej 0.64).
- **31.12, 4,3" na 0.94.8:** naprawiona kompilacja na ESP32-P4: programowe I2C pisze wprost do rejestrów GPIO, także dla pinów od IO32 (czujniki na IO32 / IO33), i po pracy oddaje piny w poprzednim stanie. RAM 130,4 kB, flash 2,34 MB. Na płytce jeszcze niesprawdzone.
- **31.12, noc, wgrane 0.94.8:** Turkus (wolne 90 kB), oba 3,5" pojemn. (119-121 kB) i 4,3" (258 kB); po 5 min bez restartów i błędów I2C, dotyku i kodeka na panelach. Na dwóch panelach pojemność zasobnika 600 → 250 kg: 600 było starą wartością domyślną programu, od 0.84 jest 250. Zostały PogPraca i Czarny (0.24.5, przejście na podział awaryjny).
- **31.12, 0.94.9 (próba, 7"):** wykres trzech dni spalania na ekranie głównym miał stałe 83 punkty na dobę, więc na 7" zajmował ok. 40% kafelka, a data łamała się na dwie linie. Szerokość i miejsce na napis liczone z kafelka i czcionki; na 2,8" bez zmian. 7": RAM 148,6 kB, flash 2,30 MB. 4,3" 0.94.8 wysłane do kanału testowego.
- **31.12, 0.94.9, domowe 2,8":** pięć modułów (PogPiwnica, pog-ST7789, Webasto, Rybki, Czarny) miało program bez `bme.yaml`, więc stary ekran rekuperatora: Wietrz 2/3 zamiast biegów 4 i 5. Dołożone te same części co w modułach przenośnych. 7" ma 0.94.9. Harmonogram rekuperatora: 09:00 bieg 3, 21:00 wyłączony. Zapis powietrza idzie teraz z KC868-A6.
- **31.12 / 1.01, kocioł, restart z braku RAM ok. 21:09 (test z SERV):** menu, wykresy i szukanie czujników zostawiały co najmniej 20 kB. Restart przy „Dodaj zaladunek”, pierwszy zasyp nie został zapisany. Ten sam ciąg w emulatorze (100 kg, 3 × −1, Dodaj, Do reszty) bierze chwilowo najwyżej 2 kB, także przy 12 kB wolnego, więc ekran zasypu jest niewinny. Podejrzane (jeszcze niesprawdzone na płytce): bufor zaległości API, do 16 kB na połączenie i trzymany do rozłączenia. 0.94.10: 8 kB, najwyżej 4 połączenia, dołki < 12 kB w dzienniku.
- **31.12, 0.94.9 wgrane:** 7", pog-ST7789, PogPiwnica, Webasto, Rybki. Czarny i Turkus zniknęły z sieci.
- **1.01, próby RAM kotła:** do 3 dodatkowych połączeń API naraz (149 encji) bez restartu, wolne 38-50 kB. Porównanie 0.94.10 na Samochodzie (połączenia / kolejka 8/5 i 4/4): najgorszy spadek przy dwóch zablokowanych klientach 42 i 35 kB, przy jednym 25 i 30 kB, więc zmiana nie wystarcza; kocioł zostaje na 0.94.8, Samochód ma 0.94.10.
- **1.01, 0.95 (gałąź):** nowy ekran zegara wybrany przez właściciela z makiety (układ A): duże kafle czujników z max i min z 24 godzin, pogoda, budzik tylko ustawiony, klikalne ikony SD, HA, zasięgu i baterii. Drugi komplet max i min od resetu z datą, kasowany osobno dla temperatury i wilgotności. Strzałki do rogów zamiast plusa. Test historii 36/36, emulator (2,8") dobry; na płytce i na 3,5"/4,3"/7" niesprawdzone.

### 1.01.2027 wieczorem: 0.96, wybór klawiszy
- 0.95 na module z pracy (kabel): start, 23 z 23 ustawień bez zmian, wolne 55-59 kB, najmniej 23 kB (sprawdzanie strony).
- `klawisze.h`: siedem pozycji (Według motywu + sześć rodzajów), lista „Klawisze” pod „Motyw”. Rysowanie w klasie obiektu, bez dodatkowych stylów na klawisz; przyciski dostają ją przez nakładkę na motyw LVGL, kafelki przez `u_kafel`, klawiatura przez zdarzenie rysowania.
- Przy okazji: w jasnych motywach biały napis na kafelkach działów ustawień i czytelna wilgotność na zegarze.
- Emulator: wszystkie rodzaje, motywy jasne i ciemne, wciśnięcie, klawiatura. Skompilowane 2,8" i 4,3". Na płytce jeszcze niesprawdzone.
- 0.96 na module z pracy: 23 ustawienia bez zmian, wolne 56 kB, najmniej 25 kB, bez błędów ekranu.

### 1.01.2027 wieczorem: 0.97, wygląd kafelków z tekstem
- Osobna lista „Wygląd kafelków” (`kafelki_wybor`): te same rodzaje co klawisze i dodatkowo Wklęsłe, przejścia pod tekstem łagodniejsze. Klasa `kl_karta` dla `u_pole` ze stylem karty albo wiersza oraz kafelków z YAML.
- Koszt: ok. 100 B stałego RAM i 0,6 kB programu (pomiar z kompilacji 2,8"). Emulator dobry, na płytce niesprawdzone. Następne próby na module w piwnicy, bez kompilacji na inne moduły do słowa właściciela.
- **0.98:** domyślnie klawisze „Połysk z krawędzią” i kafelki „Wklęsłe” (wybór właściciela), grubości krawędzi skalowane na 4,3" i 7". Wgrane na moduł z pracy, PogPiwnicę i 4,3": ustawienia bez zmian, bez błędów, wolne 58 / 70 / 257 kB. Właściciel obejrzał i zatwierdził, więc idzie do kanału testowego dla 2,8" i 4,3".

### 1.01.2027 późnym wieczorem: 0.98 w kanale testowym, 0.99 z przesuwanymi ekranami
- 0.98 w kanale testowym dla 2,8" i 4,3".
- **0.99:** ekrany przesuwane palcem: główny, Czujniki, Piec, Wentylacja, Pogoda. Pojawiają się same, gdy jest co pokazać; w RAM tylko widoczny. Emulator: przesuwanie w obie strony, motyw ciemny i jasny, polski i angielski. Edycja na ekranie (krok 3) i usunięcie starych układów później. Wgrane na PogPiwnicę: 24/24 ustawień, wolne 64 kB, najmniej 30 kB, bez błędów; właściciel: przesuwanie reaguje od razu.
- 0.98 także na obu 3,5" pojemn. i 7" (7": najmniej 10 kB, gdy właściciel biegał po menu i motywach, potem 60 kB).
- **Fałszywy alarm o historii:** „DHT 102/168” w logu to dwa czujniki (DHT1 i DHT2), a nie 102 ze 168 godzin. Okno liczy się od ostatniego pomiaru, więc czujnik, który wrócił po 66 godzinach przerwy, pokazuje mniej.
- **1.01.2027 późny wieczór, 1.00:** edycja kafelków wprost na ekranie (przytrzymanie: Zamień, Rozmiar, Nazwa, Usuń, Dodaj), piąty „Mój ekran”, lista ekranów w Ustawieniach i jednorazowa propozycja po wykryciu czegoś nowego. Test logiki (200 tys. losowych zmian), emulator pl/en i kompilacje 2,8" oraz 4,3" w porządku; wgrane na PogPiwnicę: ustawienia bez zmian, wolne 59-65 kB, najmniej 37 kB, log bez błędów. Edycję dotykiem i samą propozycję sprawdza właściciel.
- **2.01.2027 po północy:** 1.00 na słowo właściciela do kanału testowego (2,8" i 4,3") oraz na panel 4,3" i moduł z pracy.
