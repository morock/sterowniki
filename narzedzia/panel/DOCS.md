# Bociek Portal w Home Assistancie

Wszystkie moduły Boćka na jednej stronie, w menu bocznym Home Assistanta. Nie trzeba Pythona ani osobnego komputera.

1. **Uruchom** dodatek i włącz **Pokaż na pasku bocznym**.
2. Otwórz **Bociek** w menu. Moduły zgłaszają się same, zwykle w ciągu minuty.
3. W **Szczegółach** modułu nadasz mu nazwę i pomieszczenie.

Portal widzi administrator Home Assistanta. Hasło nie jest potrzebne, bo logowanie sprawdza Home Assistant.

## Opcje

- **Dostęp z sieci domowej** (domyślnie wyłączony): portal działa też pod `http://ADRES-HA:45080`, bez logowania. Bez **hasła portalu** można tam tylko oglądać.
- **Login i hasło modułów:** tylko gdy ustawiłeś je na stronach WWW modułów.

## Gdy nie widać modułów

Home Assistant i moduły muszą być w tej samej sieci: ogłoszenia nie przechodzą między sieciami ani VLAN-ami.
Dodatek działa w Home Assistant OS. W samym kontenerze Home Assistanta dodatków nie ma: użyj wersji dla Windows albo Pythona.

## Powiadomienia na telefon

1. Wklej w Home Assistancie automatyzację z pliku [powiadomienia-ha.yaml](https://github.com/morock/sterowniki/blob/portal/narzedzia/panel/powiadomienia-ha.yaml), zmień w niej `webhook_id` i nazwę telefonu.
2. W portalu kliknij **Powiadomienia**, wklej adres `http://ADRES-HA:8123/api/webhook/TWOJ_WEBHOOK_ID` i zapisz.
3. Kliknij **Wyślij próbne**. Home Assistant przyjmuje też adres z literówką, więc liczy się dopiero to, co przyszło na telefon.

Gdy wyłączy się Home Assistant albo komputer z portalem, powiadomień nie będzie.

## Konto w internecie

Opcja `serwer_kont` (adres `https://…`) jest pusta i nic nie wychodzi z domu. Gdy ją wpiszesz, w portalu pojawi się przycisk **Konto**:
tam widać dokładnie, co byłoby wysyłane, i tam się dom łączy albo odłącza. Serwer kont jest na razie wersją próbną.

---

**English:** all Bociek modules on one page in the Home Assistant sidebar. Start the add-on, turn on *Show in sidebar*, open *Bociek*.
Modules are found automatically. Home Assistant must be on the same network as the modules. The portal itself is in Polish for now.
