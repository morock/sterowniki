# Guan Lab – plan pracy

Kolejność ma znaczenie: najpierw nazwa i bezpieczeństwo kont, potem strona, potem ludzie.

## Etap 1: fundament (1 wieczór)
- [ ] Sprawdzić nazwę: YouTube, FB, Instagram, TikTok, TMview, Urząd Patentowy, domeny.
- [ ] Menedżer haseł i **nowa skrzynka e-mail tylko dla Guan Lab** (nie prywatna).
- [ ] Na każdym koncie włączyć logowanie dwuskładnikowe i zapisać kody zapasowe.

Nazwa w adresach: `guanlabbociek` (tam gdzie wolno z kropką: `guanlab.bociek`).

## Etap 2: konta (1–2 wieczory)
| Konto | Jak założyć | Co wgrać i wkleić |
|---|---|---|
| Google / YouTube | konto Google na nową skrzynkę → YouTube → Utwórz kanał (o własnej nazwie) | `ikona.png`, `tlo-youtube.png`, tekst A i B |
| Facebook | z prywatnego profilu: Strony → Utwórz stronę | `ikona.png`, `tlo-facebook.png`, tekst A |
| Instagram, TikTok | tylko zarezerwować nazwę | `ikona.png`, tekst A |
| GitHub Discussions | wg `spolecznosc.md` | powitanie stamtąd |
| Discord | później, gdy pojawią się ludzie | wg `spolecznosc.md` |
| Domena | dowolny rejestrator; przed zakupem sprawdzić cenę **odnowienia** | patrz Etap 3 |

**Tekst A (krótki):**
> Szyte na miarę. Elektronika i oprogramowanie dla domu i nie tylko. Projekt Bociek: darmowy i otwarty. 鹳
> https://morock.github.io/guanlab/

**Tekst B (długi):**
> Guan Lab to elektronika i oprogramowanie szyte na miarę. Bociek to nasz darmowy, otwarty projekt sterowników na ESP32 i ESP8266. Pokazuję budowę, naprawy i przywracanie starych urządzeń do życia, także to, co jeszcze nie działa. Chińska technologia, polskie oprogramowanie.
> Strona: https://morock.github.io/guanlab/

### Gdzie wkleić link
| Profil | Miejsce |
|---|---|
| GitHub | Settings → Public profile → **URL** |
| YouTube | Studio → Dostosowywanie → **Linki** i opis kanału |
| Facebook (strona) | Informacje → **Strona internetowa** |
| Instagram | Edytuj profil → **Linki** |
| TikTok | opis profilu (klikalny link nie zawsze jest dostępny) |
| Discord (później) | opis serwera i `#regulamin` |

## Etap 3: nowa strona (1 wieczór)
Szkielet leży w `nowa-strona/` (bez instalatora, bez formularzy i śledzenia).
- [ ] GitHub → **New repository** → nazwa `guanlab`, **Public** → Create.
- [ ] **uploading an existing file** → przeciągnąć 4 pliki z `nowa-strona/` → Commit.
- [ ] **Settings → Pages** → Source: *Deploy from a branch* → `main`, `/ (root)` → Save.
- [ ] Po kilku minutach: `https://morock.github.io/guanlab/`.
- [ ] Domena (opcjonalnie): **Settings → Pages → Custom domain**, u rejestratora rekordy według dokumentacji GitHub Pages, potem **Enforce HTTPS**.
- [ ] Po zmianie adresu w `index.html` wpisać pełny adres obrazka w `og:image` (podgląd linku).

Stara strona i instalator zostają bez zmian.

## Etap 4: treści (od 2. tygodnia)
Według `plan.md` i `tresci.md`: post powitalny, rolka, próba instalacji, potem testerzy. Nowy temat na filmy: „stare urządzenie, nowy sterownik” (przed i po).

## Etap 5: zanim weźmiesz pierwsze płatne zlecenie
To lista do sprawdzenia, nie porada prawna.
- [ ] Forma działalności: nierejestrowana (ma limit przychodu) albo firma. Potwierdzić w urzędzie lub u księgowego.
- [ ] Prosta umowa: zakres, cena, gwarancja, co po zakończeniu, czyj jest kod.
- [ ] GPL: kod oparty na GPL oddany klientowi zostaje na GPL.
- [ ] Praca przy 230 V, kotłach i gazie: wymagane uprawnienia (np. SEP) albo współpraca z kimś, kto je ma.
- [ ] Ubezpieczenie OC działalności.
- [ ] Inżynieria wsteczna: tylko sprzęt klienta, za pisemną zgodą; nie publikować cudzego firmware; wątpliwości do prawnika.
- [ ] Dane klientów (RODO) i hasła do ich sieci: nigdy w publicznym repo.

## Do przypominania autorowi
- Lepsze zdjęcia na stronę Guan Lab (gotowe moduły w obudowie lub na ścianie, dobre światło, bez nazw Wi-Fi i imion). Obiecane 24.12.
- Na razie bez ofert „na zamówienie” i „drugie życie” oraz mało o pieniądzach: zbieramy użytkowników.
