# Portal spoza domu

Portal i strony modułów otworzysz z telefonu poza domem przez prywatne, szyfrowane połączenie. **Nie przekierowuj portu portalu na routerze**: połączenie z portalem nie jest szyfrowane, a skanery znajdują takie porty same.

Jeszcze nie sprawdziliśmy tych kroków u siebie. Jeśli coś się nie zgadza, napisz w [Issues](https://github.com/morock/sterowniki/issues).

| Sposób | Dla kogo |
|:--|:--|
| **Tailscale** | najprostszy: konto, bez zmian w routerze, działa też bez publicznego adresu IP |
| **WireGuard w routerze** | bez pośrednika; router musi mieć serwer VPN i publiczny adres IP |
| **Home Assistant** | masz już dostęp do HA spoza domu: portal jest w jego menu i nie trzeba nic więcej |

## Tailscale

1. Zainstaluj [Tailscale](https://tailscale.com/download) na komputerze z portalem i zaloguj się.
2. Zainstaluj aplikację na telefonie i zaloguj się **na to samo konto**.
3. Wyłącz w telefonie Wi-Fi, włącz Tailscale i otwórz `http://NAZWA-KOMPUTERA:8080`. Gdy nazwa nie działa, wpisz adres komputera z aplikacji (zaczyna się od `100.`).
4. Ustaw **hasło do zmian** w portalu (opis w README), jeśli do Tailscale zapraszasz inne osoby.

Portal w Home Assistancie: zainstaluj dodatek Tailscale w HA i otwieraj cały Home Assistant pod adresem z Tailscale, zwykle z portem `8123`.

Strony samych modułów (`http://192.168…`) otworzysz dopiero, gdy komputer z Tailscale udostępni sieć domową (*subnet router*). Do portalu nie jest to potrzebne.
Nie włączaj **Tailscale Funnel**: wystawia stronę do całego internetu.

## WireGuard w routerze

1. Włącz w routerze serwer WireGuard i dodaj klienta (telefon).
2. Zeskanuj kod QR w aplikacji WireGuard.
3. Poza domem włącz tunel i otwórz `http://ADRES-IP-KOMPUTERA:8080`, tak jak w domu.

Klucza i kodu QR nikomu nie wysyłaj: kto je ma, jest w Twojej sieci domowej.

## Czego portal nie zrobi

Nie przełącza przekaźników, nie zmienia ustawień kotła ani rekuperacji, także spoza domu. Pokazuje stan i aktualizuje programy ze strony projektu.
