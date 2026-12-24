# Portal Boćka: plan

Cel: jedno miejsce, w którym właściciel widzi swoje moduły, wersje, ostrzeżenia i aktualizacje, najpierw w domu, potem z dowolnego miejsca.

## Etapy

| Etap | Co | Stan |
|:--|:--|:--|
| 1. Portal domowy | `narzedzia/panel` 0.2.0: moduły na żywo, zdarzenia, nazwy i pokoje, aktualizacje, hasło do zmian, pokaz na stronie | napisany, 7 prób na komputerze; czeka na próbę w prawdziwej sieci |
| 2. Łatwa instalacja | dodatek do Home Assistanta i jeden plik dla Windows, żeby nie trzeba było instalować Pythona | do zrobienia, bez decyzji |
| 3. Spoza domu bez serwera | instrukcja Tailscale / WireGuard | do zrobienia, bez decyzji |
| 4. Konta | portal w internecie dla wielu użytkowników | potrzebne decyzje niżej |

## Etap 4: jak to ma działać

- Moduły **nie** łączą się z internetowym portalem. Robi to portal domowy, z domu na zewnątrz, więc nikt nie otwiera portów na routerze.
- Połączenie domu z kontem: portal domowy pokazuje jednorazowy kod, użytkownik wpisuje go po zalogowaniu.
- Do serwera idą tylko: nazwa modułu, płytka, wersja, w sieci / nie, ostrzeżenie. **Nie idą:** nazwa i hasło Wi-Fi, adresy IP, klucze, PIN-y,
  imiona domowników, historia temperatur.
- Na początek tylko podgląd i powiadomienia. Aktualizacja z internetu dopiero później: portal domowy przyjmie wyłącznie polecenie
  „zainstaluj wersję ze strony projektu”, nigdy dowolny plik.
- **Sterowania kotłem, rekuperacją, przekaźnikami i pilotami przez internet nie będzie.** Włamanie na serwer nie może nic włączyć w cudzym domu.
- Logowanie bez własnych haseł: klucz dostępu (passkey) albo jednorazowy link na e-mail.
- RODO: polityka prywatności, usuwanie konta jednym przyciskiem, jak najmniej danych.

## Decyzje do podjęcia

1. **Czy konta są teraz potrzebne.** Propozycja: najpierw etapy 2 i 3, konta dopiero, gdy poproszą o nie użytkownicy. Serwer z cudzymi danymi
   to stały obowiązek (kopie, poprawki, RODO), także gdy projekt stoi.
2. **Domena i serwer.** Mały VPS w UE. GitHub Pages nie wystarczy, bo nie przechowuje kont.
3. **Kto odpowiada za dane użytkowników** (administrator w rozumieniu RODO) i kontakt do niego.
