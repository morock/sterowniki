# Bociek Panel

Spis modułów w sieci domowej: jaka płytka, jaki program, która wersja i czy jest nowsza na stronie projektu.
Programy ze strony aktualizujesz jednym kliknięciem.

Panel działa w domu (np. na serwerze z Windowsem), bo strona w internecie nie może przeszukiwać Twojej sieci.

## Co pokazuje

| Kolumna | Skąd |
|:--|:--|
| Moduł, adres IP | ogłoszenie mDNS modułu (`_esphomelib._tcp`) |
| Program, płytka, kanał | usługa `_bociek._tcp` (czujniki od wersji 0.1.1–0.1.3) albo nazwa projektu (`bociek.radio`, `bociek.pogodynka` …) |
| Wersja na stronie | `firmware/index.json` na stronie projektu, pobierany co 10 min |

Stany: **aktualne**, **do aktualizacji**, **nowsze niż na stronie** (wersja testowa), **tylko podgląd** (program prywatny), **inne ESPHome**.

## Bezpieczeństwo

- Przycisk **Aktualizuj** jest tylko przy programach ze strony projektu (kanał „publiczny”).
- Moduły domowe (`czujniki-dom.yaml`, `czujniki-esp32-dom.yaml`) i prywatne (`esptool.*`, `kolajtool.*`: kocioł, PogPiwnica, rybki…) panel **tylko pokazuje**. Wgranie publicznego programu skasowałoby ich ustawienia, liczniki i domowe Wi-Fi.
- Aktualizacja idzie tą samą drogą co z panelu WWW modułu: moduł sam pobiera program ze strony projektu.

## Uruchomienie na Windows

1. Potrzebny Python 3.10 lub nowszy (`py --version`).
2. Skopiuj katalog `narzedzia/panel` na serwer (albo cały projekt: `git clone https://github.com/morock/sterowniki`).
3. Kliknij dwa razy **`start_panelu.bat`**. Za pierwszym razem utworzy `.venv` i zainstaluje `zeroconf`.
4. Zapora Windows zapyta o dostęp dla Pythona: zezwól w **sieciach prywatnych**. Bez tego panel nie zobaczy modułów (mDNS, UDP 5353).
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
