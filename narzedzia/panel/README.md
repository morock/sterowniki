# Bociek Portal (dawniej Bociek Panel)

Wszystkie moduły w domu na jednej stronie: co się w nich dzieje, która wersja programu, co się zmieniło i czy jest nowsza wersja.
Działa na komputerze w domu, bez konta i bez chmury. Strona w internecie nie może przeszukiwać Twojej sieci, dlatego to osobny program.

## Co potrafi

- **Moduły:** karty według pomieszczeń: rola, stan na żywo, ostrzeżenie, płytka, wersja. W **Szczegółach** nadasz własną nazwę, pomieszczenie i notatkę.
- **Zdarzenia:** nowy moduł, zniknął, wrócił, zmiana wersji, ostrzeżenie i jego koniec (500 ostatnich).
- **Aktualizacja** jednym kliknięciem, tylko dla programów ze strony projektu.
- **Pokaz bez modułów:** `python bociek_panel.py --demo`.

| Dane | Skąd |
|:--|:--|
| Moduł, adres, wersja | ogłoszenia mDNS (`_esphomelib._tcp`, `_bociek._tcp`) |
| Rola, stan, ostrzeżenie, ekran | sieć modułów, UDP 45028: portal tylko słucha i nie potrzebuje klucza |
| Najnowsza wersja | `firmware/index.json` na stronie projektu, co 10 min |

## Bezpieczeństwo

- Oglądać może każdy w domowej sieci. **Hasło do zmian** (nazwy, aktualizacje) ustawisz poleceniem
  `.venv\Scripts\python bociek_panel.py --ustaw-haslo`. Bez hasła zmieniać też może każdy w sieci.
- **Nie wystawiaj portalu do internetu** przez przekierowanie portu na routerze: połączenie nie jest szyfrowane. Spoza domu użyj Tailscale albo WireGuard.
- Przycisk **Aktualizuj** jest tylko przy programach ze strony. Program domowy albo prywatny portal pokazuje, ale go nie rusza,
  bo publiczny skasowałby jego ustawienia, liczniki i Wi-Fi.
- **Powiadomienia na telefon** (przez Home Assistanta): moduł zniknął na 10 minut, wrócił albo ma ostrzeżenie. Automatyzacja do wklejenia: [powiadomienia-ha.yaml](powiadomienia-ha.yaml).
  Adres webhooka zostaje w `dane.json` i nie pokazuje się na stronie. Dla modułów przenośnych powiadomienia można wyłączyć.
- Portal niczym nie steruje: nie przełącza przekaźników, nie zmienia ustawień modułów.
- `dane.json` (nazwy, zdarzenia, skrót hasła) i `panel.ini` zostają na Twoim komputerze i nie trafiają do repozytorium.

## Instalacja

| Sposób | Co zrobić |
|:--|:--|
| **Home Assistant OS** | sklep z dodatkami (aplikacjami) → menu ⋮ → **Repozytoria** → `https://github.com/morock/sterowniki` → **Bociek Portal**. Opis: [DOCS.md](DOCS.md) |
| **Windows, jeden plik** | `BociekPortal.exe`: kliknij dwa razy, strona otworzy się sama |
| **Windows lub Linux z Pythonem** | niżej |

Dostęp z telefonu poza domem: [SPOZA-DOMU.md](SPOZA-DOMU.md).

### Plik dla Windows

1. Uruchom `BociekPortal.exe`. Plik nie ma płatnego podpisu, więc Windows może ostrzec: **Więcej informacji → Uruchom mimo to**. Uruchamiaj tylko plik pobrany od nas.
2. Zezwól zaporze na dostęp w **sieciach prywatnych**.
3. Nie zamykaj czarnego okna, bo portal przestanie działać. Drugie kliknięcie pliku tylko otwiera stronę.

- **Start razem z Windowsem:** naciśnij Win+R, wpisz `shell:startup` i wklej tam skrót do pliku.
- **Hasło do zmian:** w oknie poleceń `BociekPortal.exe --ustaw-haslo`.
- **Dane i `panel.ini`:** `%LOCALAPPDATA%\Bociek Portal`.

## Uruchomienie z Pythonem (Windows)

1. Potrzebny Python 3.10 lub nowszy (`py --version`).
2. Skopiuj katalog `narzedzia/panel` na serwer (albo cały projekt: `git clone https://github.com/morock/sterowniki`).
3. Kliknij dwa razy **`start_panelu.bat`**. Za pierwszym razem utworzy `.venv` i zainstaluje `zeroconf`.
4. Zapora Windows zapyta o dostęp dla Pythona: zezwól w **sieciach prywatnych**. Bez tego panel nie zobaczy modułów (mDNS UDP 5353, sieć modułów UDP 45028).
5. Otwórz **http://localhost:8080**, a z telefonu lub innego komputera **http://SERV:8080** (albo adres IP serwera).

Ustawienia: skopiuj `panel.ini.przyklad` jako `panel.ini` (port, dostęp tylko z serwera, login i hasło panelu WWW modułów).

### Start razem z Windowsem

W PowerShell (jako zwykły użytkownik, ścieżkę popraw na swoją):

```powershell
$d = "C:\sterowniki\narzedzia\panel"
schtasks /Create /TN "Bociek Panel" /SC ONLOGON /RL LIMITED /F `
  /TR "`"$d\.venv\Scripts\pythonw.exe`" `"$d\bociek_panel.py`""
```

Najpierw uruchom raz `start_panelu.bat`, żeby powstało `.venv`. Usunięcie: `schtasks /Delete /TN "Bociek Panel" /F`.

## Home Assistant

Plik **`home-assistant.yaml`**: karta na pulpit (spis modułów Boćka z wersjami i stanem) i skrypt „Aktualizuj wszystkie”.
HA i tak pokazuje aktualizacje modułów w **Ustawienia → Aktualizacje**, a karta zbiera je w jednym miejscu.

### Cały pulpit „Moduły”

Plik **`pulpit-ha-moduly.yaml`**: Bociek Panel na górze, a pod nim lista modułów ESPHome z filtrem, sortowaniem i szukaniem. Działające moduły są zawsze na górze listy.

1. Dodaj pomocniki (**Ustawienia → Urządzenia oraz usługi → Pomocnicy**):
   - lista `input_select.moduly_filtr`: `Wszystkie`, `Działające`, `Niedostępne`, `Do aktualizacji`, `Słaby zasięg`
   - lista `input_select.moduly_sortowanie`: `Nazwa`, `Zasięg Wi-Fi`, `Wersja`, `Pomieszczenie`, `Ostatnia zmiana`
   - tekst `input_text.moduly_szukaj`, minimalna długość 0
2. Dodaj nowy pusty pulpit, otwórz jego **edytor konfiguracji YAML** (całego pulpitu, nie widoku) i wklej plik.
3. Zamień `ADRES-SERWERA` na adres IP komputera z panelem.

## Gdy czegoś nie widać

- **Brak modułów:** zapora Windows albo serwer w innej sieci lub VLAN niż moduły (mDNS nie przechodzi między sieciami).
- **Czujniki z „nieznaną wersją”:** starszy program bez usługi `_bociek._tcp`. Zaktualizuj go raz w panelu WWW modułu (przycisk „Oprogramowanie”), potem panel rozpozna go sam.
- **„Moduł nie widzi nowej wersji”:** moduł nie ma dostępu do internetu albo strona projektu jest chwilowo niedostępna.
- **Moduł jest, ale bez stanu na żywo:** ma starszy program albo zapora nie wpuszcza UDP 45028.
- **„Nieznana nazwa komputera”:** wpisz nazwę, pod którą otwierasz portal, w `panel.ini` (`nazwy = ...`).

Próby programu: `python test_panel.py`, dodatku w Dockerze: `bash test_dodatku.sh`. Plik exe buduje `.github/workflows/portal.yml`.
Przy zmianie wersji popraw ją w `bociek_panel.py`, `config.yaml` i `CHANGELOG.md`.
