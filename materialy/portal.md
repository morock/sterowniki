# Portal Boćka: plan

Cel: jedno miejsce, w którym właściciel widzi swoje moduły, wersje, ostrzeżenia i aktualizacje, najpierw w domu, potem z dowolnego miejsca.

## Etapy

| Etap | Co | Stan |
|:--|:--|:--|
| 1. Portal domowy | `narzedzia/panel` 0.2.0: moduły na żywo, zdarzenia, nazwy i pokoje, aktualizacje, hasło do zmian, pokaz na stronie | napisany, 7 prób na komputerze; czeka na próbę w prawdziwej sieci |
| 2. Łatwa instalacja | dodatek do Home Assistanta i jeden plik dla Windows, żeby nie trzeba było instalować Pythona | 0.3.0: napisane, buduje się w GitHub Actions; czeka na próbę w domu |
| 3. Spoza domu bez serwera | instrukcja Tailscale / WireGuard | opis w `narzedzia/panel/SPOZA-DOMU.md`, czeka na próbę |
| 4. Konta | `narzedzia/konta` 0.2.0 i portal domowy 0.5.0: panel użytkownika, administratora i statystyki | próba z 25.12.2026: działa na jednym komputerze, nie jest wystawiona |

## Etap 4: jak to ma działać

- Moduły **nie** łączą się z internetowym portalem. Robi to portal domowy, z domu na zewnątrz, więc nikt nie otwiera portów na routerze.
- Połączenie domu z kontem: portal domowy pokazuje jednorazowy kod, użytkownik wpisuje go po zalogowaniu.
- Do serwera idą tylko: nazwa modułu, płytka, wersja, w sieci / nie, ostrzeżenie. **Nie idą:** nazwa i hasło Wi-Fi, adresy IP, klucze, PIN-y,
  imiona domowników, historia temperatur.
- Aktualizacja z konta działa dopiero po osobnej zgodzie w portalu domowym. Portal przyjmuje wyłącznie numer modułu i instaluje wersję ze strony
  projektu, nigdy dowolny plik. Kocioł, rekuperacja i moduły o nieznanej roli są wyłączone.
- **Sterowania kotłem, rekuperacją, przekaźnikami i pilotami przez internet nie będzie.** Włamanie na serwer nie może nic włączyć w cudzym domu.
- Logowanie bez własnych haseł: klucz dostępu (passkey) albo jednorazowy link na e-mail.
- RODO: polityka prywatności, usuwanie konta jednym przyciskiem, jak najmniej danych.

Napisane są logowanie jednorazowym linkiem, połączenie kodem, aktualizacje z konta, zgłoszenia i anonimowe statystyki za zgodą. Nie ma jeszcze: klucza dostępu (passkey) ani
powiadomień.

## Co widać w statystykach

- **Pobrania:** pliki z wydań na GitHubie. Instalacji prosto ze strony (GitHub Pages) i aktualizacji modułów GitHub nie liczy.
- **Pracujące urządzenia i wersje:** tylko z domów, w których działa portal domowy i właściciel włączył konto albo anonimowe statystyki.

## Uruchomienie i koszty

Serwer stanie na komputerze, który i tak działa cały czas, w osobnej maszynie wirtualnej, przez tunel Cloudflare, bez otwartego portu.
Home Assistant zostaje osobno. Wynajęty serwer nie jest potrzebny.

| Pozycja | Koszt (sprawdzone 25.12.2026) |
|:--|:--|
| GitHub: kod, strona, wydania | 0 zł |
| Tunel Cloudflare | plan darmowy, wymaga własnej domeny |
| Domena .pl | w OVH ok. 17 zł netto za pierwszy rok, potem ok. 59 zł netto rocznie |

## Decyzje do podjęcia

1. **Nazwa i domena.**
2. **Kto odpowiada za dane użytkowników** (administrator w rozumieniu RODO) i kontakt do niego. Do tego czasu konta tylko na zaproszenie, dla domowników.
3. **Poczta do wysyłania linków.** Na początek wystarczy link podany przez administratora.

## Zanim etapy 1–3 trafią do użytkowników

1. Próba `BociekPortal.exe` na prawdziwym Windowsie w sieci z modułami: ile modułów widzi, czy jest stan na żywo, czy zapora pyta raz. Wersja z Pythona sprawdzona 24.12.2026: 19 modułów, 18 na żywo.
2. Próba dodatku w Home Assistancie z gałęzi: adres repozytorium `https://github.com/morock/sterowniki#portal`.
3. Scalić z `main` razem z wydaniem 0.46. Sklep HA czyta gałąź `main`, więc od tej chwili dodatek jest publiczny.
4. Dołożyć plik exe do publikacji strony (`pages.yml`) i link na stronie Instalacja, poprawić pokaz portalu.
