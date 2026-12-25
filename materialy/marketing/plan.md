# Bociek – plan marketingowy na start

## Dla kogo
1. **Palący ekogroszkiem**, którzy chcą wiedzieć, ile zostało węgla i czy piec nie zgasł (często bez Home Assistanta).
2. **Użytkownicy Home Assistanta i ESPHome**, którzy chcą tani ekran dotykowy na ścianę.
3. **Majsterkowicze z płytką CYD 2,8" w szufladzie**, którzy szukają gotowego zastosowania.
4. Właściciele rekuperatorów i akwariów (później).

Na start: grupy 2 i 3. Mają sprzęt, umieją go wgrać i zgłoszą błąd. Grupa 1 to najmocniejsza historia do filmów.

## Czym się wyróżnia
- Instalacja z przeglądarki, bez kompilowania i pisania YAML.
- Jeden program, wiele ról: kocioł, zegar z pogodą, akwarium, rekuperacja.
- Moduły widzą się w sieci bez serwera i bez Home Assistanta, a z HA też działają.
- Kocioł jest tylko obserwowany, sterownik nie ingeruje w jego pracę.
- Darmowy, otwarty (GPL-3.0), po polsku.

## Co wolno obiecywać
- **Sprawdzone:** stabilna 0.55 (wydanie v2026.12.25) na ekranach 2,8", 4,3" i 7". Oba 3,5" oraz nowsze czujniki i rekuperatory: „w testach”. Nie pisać jako gotowe: trybu awaryjnego, portalu z kontami, powiadomień na telefon.
- Inne rzeczy tylko zgodnie ze stanem na stronie. Plany nazywać „w przygotowaniu”.
- Przy kotle i rekuperacji zawsze: *„Projekt hobbystyczny, bez gwarancji. Nie zastępuje zabezpieczeń kotła ani instalacji. 230 V na własną odpowiedzialność.”*

## Kanały na start
| Kanał | Po co | Kiedy |
|---|---|---|
| GitHub Discussions | jedno miejsce na problemy, widoczne w wyszukiwarkach | tydzień 1 |
| Istniejące grupy i fora | tu są już pierwsi użytkownicy | od tygodnia 2 |
| Strona na Facebooku | miejsce, do którego można odesłać | tydzień 2 |
| YouTube (Shorts + 1 film) | te same rolki idą też na Reels | od tygodnia 2 |
| Discord | dopiero gdy 3–5 osób coś napisze, pusty serwer zniechęca | tydzień 4 lub później |

Własnej grupy na FB, TikToka i bloga na razie nie zakładać: za dużo pracy dla jednej osoby.

## Plan na 4 tygodnie (ok. 3–4 godziny tygodniowo)
**Tydzień 1: porządek przed gośćmi**
- [ ] Zainstalować 2,8" ze strony na świeżej płytce i zapisać, gdzie można się zgubić.
- [ ] Zdecydować o pasku „Strona w budowie” (zostawić z zaproszeniem do testów albo zdjąć).
- [ ] Włączyć Discussions (`spolecznosc.md`).
- [ ] Nagrać surowe ujęcia do 2–3 rolek.

**Tydzień 2: pierwsze wyjście**
- [ ] Założyć stronę FB i kanał YT, dodać post 1 i rolkę 1.
- [ ] Jeden wpis „szukam testerów” w **jednej** grupie (post 3). Odpowiadać przez 2–3 dni.

**Tydzień 3: film**
- [ ] Nagrać i dodać film o instalacji, post 2, rolkę 2.
- [ ] Wpis w drugim miejscu, już z linkiem do filmu.

**Tydzień 4: wnioski**
- [ ] Rolka 3, artykuł na elektrodzie lub Forbocie.
- [ ] Spisać 3 najczęstsze pytania i dodać odpowiedzi w Discussions.
- [ ] Sprawdzić, skąd przyszli ludzie (GitHub: Insights → Traffic, dane tylko z 14 dni) i wybrać 1–2 kanały na dalej.

## Gdzie szukać pierwszych użytkowników
Nazwy trzeba potwierdzić (nie sprawdzałem, czy działają i jakie mają zasady).

| Miejsce | Co tam napisać |
|---|---|
| Grupy FB o Home Assistant po polsku | ekran 2,8" i panele, prośba o testy |
| forum.arturhome.pl (Home Assistant PL) | opis projektu w dziale o DIY |
| elektroda.pl (dział DIY) | artykuł z budową |
| forbot.pl (projekty użytkowników) | artykuł z budową |
| Grupy i fora o kotłach na ekogroszek | licznik węgla, prostym językiem |
| community.home-assistant.io („Share your Projects”), Reddit r/Esphome, r/homeassistant | po angielsku, z uwagą, że interfejs jest po polsku |
| Discord ESPHome | tylko na kanale do pokazywania projektów |

**Przed każdym wpisem:** przeczytać regulamin (autopromocja, linki, dni na chwalenie się), w razie wątpliwości zapytać moderatora. Pisać jako autor, nie wklejać tego samego tekstu wszędzie jednego dnia.

## Decyzje i kierunek (24.12.2026)
- Filmy z głosem i twarzą autora. Imion, nazwiska i dzieci nie zapisywać w repo bez wyraźnej decyzji.
- Języki: po polsku głos, po angielsku napisy, tytuły i opisy. Niemiecki i czeski dopiero, gdy ktoś stamtąd się odezwie. Po chińsku nic poza ewentualnym znakiem 鹳 (bocian).
- Nazwa: **Guan Lab 鹳** jako marka, „Bociek” zostaje jako nazwa sterowników. Dostępność nazwy niesprawdzona do końca.
- Chińskie sklepy i firmy polecać otwarcie: tylko rzeczy samemu sprawdzone, z wadami też. Linki partnerskie, darmowe próbki i płatne materiały zawsze oznaczać. Nie pisać „partner” bez umowy.

## Zarabianie przy darmowym programie (licencja GPL-3.0 zostaje)
| Etap | Źródło | Uwagi |
|---|---|---|
| 1. od razu | dobrowolne wpłaty (Suppi, buycoffee.to, Ko-fi, GitHub Sponsors) | na stronie czeka miejsce „Postaw kawę” |
| 1. od razu | linki partnerskie do sprawdzonych części (np. AliExpress) | zawsze oznaczone jako partnerskie, tylko rzeczy sprawdzone |
| 2. z widzami | funkcje na zamówienie, pomoc w uruchomieniu, YouTube | przychód trzeba rozliczać |
| 2. z widzami | obudowy: pliki STL i gotowe wydruki | tylko własne albo z licencją pozwalającą na sprzedaż |
| 3. sklep | zestawy i gotowe moduły | najpierw sprawdzić: działalność, podatki, CE, bezpieczeństwo produktów, elektroodpady (BDO); przy 230 V szczególnie |

- GPL pozwala sprzedawać, także innym. Przewagą jest marka, dokumentacja, pomoc i sprawdzony sprzęt.
- Inżynieria wsteczna: publikować własne opisy i kod, nie cudze programy ani kopie pamięci.
