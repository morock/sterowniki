# Bociek Konta

Serwer kont do portalu: właściciel widzi swoje moduły spoza domu, administrator widzi statystyki. Wersja próbna 0.2.0, nigdzie jeszcze nie wystawiona.

| Panel | Co w nim jest |
|:--|:--|
| Użytkownik | moje domy i moduły (płytka, wersja, w sieci, ostrzeżenie, aktualizacja po zgodzie w domu), zgłoszenia, kopia danych, usunięcie konta |
| Administrator | liczba pracujących modułów, wersje, płytki, pobrania z GitHuba, konta (zaproszenie, blokada, usunięcie), zgłoszenia |

## Próba na jednym komputerze

Potrzebny jest tylko Python 3.10 lub nowszy.

```bash
python bociek_konta.py --demo
```

Serwer wypisze link administratora, dane są zmyślone. Na prawdziwo: skopiuj `konta.ini.przyklad` jako `konta.ini` i załóż swoje konto.

```bash
python bociek_konta.py --admin twoj@adres.pl
```

Portal domowy łączy się po wpisaniu `konta = http://localhost:8090` w jego `panel.ini` (oba programy na jednym komputerze). Pojawi się w nim przycisk **Konto**.
Połączenie z innego komputera wymaga `https`, czyli tunelu.

## Jak to jest zabezpieczone

- Moduły nie łączą się z serwerem. Robi to portal domowy, na zewnątrz, dopiero po kliknięciu właściciela, i pokazuje mu, co wysyła.
- Serwer może przekazać do domu jedno: numer modułu do aktualizacji. Portal przyjmie to dopiero po zgodzie włączonej w domu (przycisk **Konto**),
  sam bierze program ze strony projektu i sam sprawdza, czy wolno. Kocioł, rekuperacja i moduły o nieznanej roli odpadają. Zlecenie trafia do **Zdarzeń** w domu.
- Nie ma haseł. Logowanie to link na 15 minut, jednorazowy. W bazie są tylko skróty linków, sesji, kodów i kluczy.
- Administrator widzi adres e-mail i liczby. Nazw domów i modułów użytkownika w panelu nie ma (właściciel serwera ma je jednak w pliku bazy).
- Przy zapytaniu o link odpowiedź jest zawsze ta sama, więc nie da się sprawdzić, kto ma konto.
- Próby są liczone: linki, logowania, kody, zgłoszenia i meldunki.

Próby: `python test_konta.py` oraz `python ../panel/test_panel.py` (portal i serwer razem).

## Wystawienie w internecie

1. Osobna maszyna wirtualna lub kontener na komputerze, który działa cały czas. W nim serwer i `cloudflared`, oba na tej samej maszynie, `nasluch = 127.0.0.1`, `za_tunelem = tak`.
2. Domena podpięta do Cloudflare, tunel na `http://127.0.0.1:8090`, w `konta.ini` `adres = https://…`. Portów na routerze się nie otwiera.
3. Poczta do linków (`smtp_…`). Bez niej link daje administrator ręcznie.
4. Kopia `konta.db` co noc na inny dysk, z hasłem.
5. Przed `rejestracja = otwarta`: wpisany `kontakt`, przejrzana strona Prywatność i osoba odpowiedzialna za dane.
