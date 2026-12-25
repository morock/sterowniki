"use strict";
// Portal po angielsku: strona powstaje po polsku, a tu tłumaczy się gotowe napisy (całe fragmenty tekstu, nie słowa).
// Nazwy i notatki użytkownika mają w HTML translate="no". Silnik jest ten sam w narzedzia/panel i narzedzia/konta.
const JEZYK = (() => {
  let j = null;
  try { j = localStorage.getItem("bociek-jezyk"); } catch {}
  return j === "pl" || j === "en" ? j : /^pl\b/i.test(navigator.language || "pl") ? "pl" : "en";
})();
const JEZYK_BRAK = new Set();   // napisy bez tłumaczenia, do testów
function T(tekst) {
  if (JEZYK === "pl") return tekst;
  const t = tekst.replace(/\s+/g, " ").trim();
  if (!t || !/\p{L}{2}/u.test(t)) return tekst;
  let w = Object.hasOwn(EN, t) ? EN[t] : null;
  if (w === null) for (const [wzor, na] of EN_WZORY) if (wzor.test(t)) { w = t.replace(wzor, na); break; }
  if (w === null) { JEZYK_BRAK.add(t); return tekst; }
  return tekst.match(/^\s*/)[0] + w + tekst.match(/\s*$/)[0];
}
function jezykZmien() { try { localStorage.setItem("bociek-jezyk", JEZYK === "pl" ? "en" : "pl"); } catch {} location.reload(); }
if (JEZYK !== "pl") {
  const ATRYBUTY = ["placeholder", "title", "aria-label"], wlasne = e => e?.closest?.("[translate=no], script, style");
  const napis = n => { if (wlasne(n.parentElement)) return; const t = T(n.data); if (t !== n.data) n.data = t; };
  const cechy = e => { if (!wlasne(e)) for (const a of ATRYBUTY) if (e.hasAttribute(a)) { const s = e.getAttribute(a), t = T(s); if (t !== s) e.setAttribute(a, t); } };
  const drzewo = w => {
    if (w.nodeType === 3) return napis(w);
    if (w.nodeType !== 1) return;
    cechy(w); w.querySelectorAll("[placeholder],[title],[aria-label]").forEach(cechy);
    const chodzi = document.createTreeWalker(w, NodeFilter.SHOW_TEXT);
    while (chodzi.nextNode()) napis(chodzi.currentNode);
  };
  document.documentElement.lang = JEZYK;
  queueMicrotask(() => drzewo(document.documentElement));   // to, co było na stronie przed skryptem (słownik jest niżej)
  new MutationObserver(l => l.forEach(z => z.type === "childList" ? z.addedNodes.forEach(drzewo) : z.type === "characterData" ? napis(z.target) : cechy(z.target)))
    .observe(document.documentElement, { childList: true, subtree: true, characterData: true, attributes: true, attributeFilter: ATRYBUTY });
}
// ---- koniec silnika ----
const enTemu = t => t.replace(/^teraz$/, "just now").replace(/^(\d+) min temu$/, "$1 min ago").replace(/^(\d+) h temu$/, "$1 h ago").replace(/^(\d+) dni temu$/, "$1 days ago");
// nazwy programów i płytek ze spisu na stronie projektu
const enNazwa = t => Object.hasOwn(EN, t) ? EN[t] : t.replace(/^Moduły domowe/, "Home modules").replace(/^Moduł /, "Module ").replace(/^Radio internetowe/, "Internet radio").replace(/^czujniki$/, "sensors")
  .replace(/ z ekranem (\d),(\d+")/, " with a $1.$2 screen").replace(/(\d),(\d")/g, "$1.$2");
const EN = {
  "Bociek Portal – moduły w sieci": "Bociek Portal – modules on your network", "Szukam modułów w sieci…": "Looking for modules on the network…",
  "Moduły": "Modules", "Zdarzenia": "Events", "Powiadomienia": "Notifications", "Konto": "Account", "Zaloguj": "Log in", "Wyloguj": "Log out",
  "Szukaj: nazwa, pokój, IP, płytka…": "Search: name, room, IP, board…", "Szukaj modułu": "Search for a module", "inne moduły ESPHome": "other ESPHome modules",
  "niedostępne": "offline", "Sprawdź wersje": "Check versions", "Aktualizuj wszystkie": "Update all", "Aktualizuj": "Update", "Trwa…": "Working…", "Szczegóły": "Details",
  "Przycisk „Aktualizuj” jest tylko przy programach ze strony projektu. Program domowy albo prywatny aktualizuje się tak, jak był wgrany: publiczny skasowałby jego ustawienia i liczniki.":
    "The “Update” button appears only for programs from the project website. A home-built or private program is updated the way it was installed: the public one would erase its settings and counters.",
  "aktualny": "up to date", "do aktualizacji": "update available", "nowszy niż na stronie": "newer than the website", "nie wiadomo": "unknown", "inne ESPHome": "other ESPHome",
  "prywatny": "private", "domowy": "home-built", "modułów w sieci": "modules online", "z ostrzeżeniem": "with a warning", "wersja nieznana": "version unknown",
  "Kocioł": "Boiler", "Moduł": "Module", "Czujniki": "Sensors", "Akwarium": "Aquarium", "Rekuperacja": "Ventilation", "Nic nie pasuje do filtrów.": "Nothing matches the filters.",
  "Nie widzę jeszcze żadnych modułów. Sprawdź, czy ten komputer i moduły są w tej samej sieci, a zapora Windows wpuszcza Pythona.":
    "No modules found yet. Check that this computer and the modules are on the same network and that Windows Firewall allows Python.",
  "Bez pomieszczenia": "No room", "Stan": "Status", "Na ekranie": "On screen", "Program": "Program", "Wersja": "Version", "Na stronie": "On the website", "Płytka": "Board", "Układ": "Chip",
  "Nazwa w sieci": "Network name", "Widziany": "Last seen", "Adres": "Address", "Zmiany": "Changes", "strona modułu": "module page", "co nowego": "what's new",
  "na ekranach 2,8\" włącza się ją w Ustawienia → RAM": "on 2.8\" screens you turn it on in Settings → RAM", "Nazwa w portalu": "Name in the portal", "Pomieszczenie": "Room", "Notatka": "Note",
  "Usuń z listy": "Remove from list", "Zamknij": "Close", "Zapisz": "Save", "Anuluj": "Cancel", "Nie udało się": "That didn't work", "teraz": "just now",
  "Konto w internecie": "Online account", "Zaloguj się na": "Log in at", "i wpisz kod (ważny 15 minut):": "and enter the code (valid for 15 minutes):",
  "Dom jest połączony z kontem na": "Your home is linked to an account at", "Teraz nic nie wychodzi z domu. Po połączeniu zobaczysz swoje moduły także poza domem. Sterować się stamtąd nie da.":
    "Right now nothing leaves your home. Once linked, you can see your modules when you are away too. They cannot be controlled from there.",
  "Pozwól zlecać aktualizacje z konta": "Allow updates to be requested from the account", "Tylko wersja ze strony projektu. Kocioł i rekuperację aktualizuje się wyłącznie stąd.":
    "Only the version from the project website. Boiler and ventilation modules can be updated only from here.",
  "Co dokładnie jest wysyłane": "What exactly is sent", "Anonimowo: tylko płytka, program, wersja i czy moduł jest w sieci, bez nazw i konta. Nigdy: Wi-Fi, adresy IP, hasła, temperatury.":
    "Anonymously: only the board, program, version and whether the module is online, without names or an account. Never: Wi-Fi, IP addresses, passwords, temperatures.",
  "Wyłącz": "Turn off", "Odłącz": "Unlink", "Tylko anonimowe statystyki": "Anonymous statistics only", "Połącz z kontem": "Link to an account",
  "Powiadomienia na telefon": "Phone notifications", "Wysyła je Home Assistant przez webhook. Gotowa automatyzacja jest w pliku": "Home Assistant sends them through a webhook. A ready-made automation is in the file",
  "Wyłączone.": "Off.", "Adres webhooka": "Webhook address", "zapisany, wklej nowy, aby zmienić": "saved, paste a new one to change it", "gdy moduł ma ostrzeżenie": "when a module has a warning",
  "Których modułów pilnować": "Which modules to watch", "Odznacz przenośne i te, które często odłączasz.": "Clear portable modules and those you often unplug.", "Wyślij próbne": "Send a test",
  "Wklej adres webhooka.": "Paste the webhook address.", "Wysyłam…": "Sending…", "Wysłane. Sprawdź telefon.": "Sent. Check your phone.", "Hasło portalu": "Portal password",
  "Oglądać można bez hasła, potrzebne jest do zmian i aktualizacji.": "You can look around without a password. It is needed for changes and updates.", "Hasło": "Password",
  "Jeszcze nic się nie wydarzyło.": "Nothing has happened yet.", "Brak połączenia z portalem. Czy program na komputerze działa?": "No connection to the portal. Is the program running on the computer?",
  "Nowy moduł w sieci": "New module on the network", "Moduł zniknął z sieci": "Module went offline", "Moduł wrócił do sieci": "Module is back online", "Ostrzeżenie minęło": "The warning has cleared",
  "Aktualizacja zlecona z konta w internecie": "Update requested from the online account", "Łączę się z modułem…": "Connecting to the module…", "Tego modułu nie można aktualizować z panelu.": "This module cannot be updated from the portal.",
  "Moduł sprawdza aktualizację…": "The module is checking for an update…", "Moduł pobiera i wgrywa program, potem uruchomi się ponownie (1–3 min).": "The module is downloading and installing the program, then it will restart (1–3 min).",
  "Moduł pobiera i wgrywa program…": "The module is downloading and installing the program…", "Zaktualizowano.": "Updated.", "Moduł nie zgłosił nowej wersji w ciągu 10 min.": "The module did not report the new version within 10 min.",
  "Panel WWW modułu wymaga hasła: wpisz login i hasło modułów w ustawieniach portalu.": "The module's web page needs a password: enter the modules' login and password in the portal settings.",
  "Otwórz portal z menu Home Assistanta.": "Open the portal from the Home Assistant menu.", "Nieznana nazwa komputera. Wpisz ją w ustawieniach portalu (nazwy).": "Unknown computer name. Add it to the portal settings (nazwy).",
  "Zaloguj się, żeby zobaczyć konto.": "Log in to see the account.", "Zaloguj się, żeby zobaczyć powiadomienia.": "Log in to see the notifications.", "Odrzucone: zapytanie spoza strony panelu.": "Rejected: the request did not come from the portal page.",
  "Złe zapytanie.": "Bad request.", "Zmieniać można w Home Assistancie albo po ustawieniu hasła portalu w opcjach dodatku.": "Changes can be made in Home Assistant, or after you set a portal password in the add-on options.",
  "Zaloguj się, żeby coś zmienić.": "Log in to make changes.", "Tego modułu nie można teraz aktualizować.": "This module cannot be updated right now.", "Nie ma takiego modułu.": "There is no such module.",
  "Ten moduł jest w sieci, więc wróciłby na listę.": "This module is online, so it would come back to the list.", "W pokazie nie ma łączenia z kontem.": "Account linking is not available in the demo.",
  "Serwer kont odmówił.": "The account server refused.", "W pokazie nie ma powiadomień.": "Notifications are not available in the demo.", "Za dużo prób. Poczekaj minutę.": "Too many attempts. Wait a minute.",
  "Panel nie ma ustawionego hasła.": "The portal has no password set.", "Serwer kont nie jest jeszcze ustawiony.": "The account server is not set up yet.", "To nie jest poprawny adres.": "This is not a valid address.", "Najpierw zapisz adres webhooka.": "Save the webhook address first.", "Złe hasło.": "Wrong password.", "Wklej cały adres webhooka z Home Assistanta, np. http://homeassistant.local:8123/api/webhook/…":
    "Paste the full webhook address from Home Assistant, e.g. http://homeassistant.local:8123/api/webhook/…", "Poza domem adres musi zaczynać się od https://": "Outside your home the address must start with https://",
  "Brak połączenia z Home Assistantem.": "No connection to Home Assistant.", "Zła lista modułów.": "Bad list of modules.", "Najpierw połącz dom z kontem.": "Link your home to an account first.",
  "Brak połączenia z serwerem kont.": "No connection to the account server.", "Serwer kont odpowiedział niezrozumiale.": "The account server sent an answer the portal does not understand.",
  "Serwer nie zna już tego domu. Można połączyć go od nowa.": "The server no longer knows this home. You can link it again.", "nie ma": "not found", "program ze strony": "program from the website",
  "program domowy": "home-built program", "program prywatny": "private program", "nie wiadomo, skąd program": "program of unknown origin",
};
const EN_WZORY = [
  [/^(teraz|\d+ (min|h|dni) temu)$/, enTemu], [/^wersja (\S+)( → \S+)?$/, "version $1$2"], [/^Niedostępny, widziany (.+)$/, (_, t) => "Offline, last seen " + enTemu(t).replace("–", "never")],
  [/^Wersja (\S+) · spis programów: (.+)$/, (_, w, t) => `Version ${w} · program list: ${t === "jeszcze nie pobrany" ? "not downloaded yet" : enTemu(t)}`],
  [/^Błąd (\d+)$/, "Error $1"], [/^Nowy moduł w sieci, wersja (.+)$/, "New module on the network, version $1"], [/^Program (\S+ → \S+)$/, "Program $1"],
  [/^Moduł nie widzi nowej wersji \(stan: (.*)\)\. Sprawdź, czy ma dostęp do internetu\.$/, "The module does not see a new version (status: $1). Check that it has internet access."],
  [/^Moduł odpowiedział błędem (\d+)\.$/, "The module answered with error $1."], [/^Brak połączenia z modułem: (.*)$/, "No connection to the module: $1"],
  [/^Home Assistant odpowiedział błędem (\d+)\.$/, "Home Assistant answered with error $1."], [/^Serwer kont odpowiedział błędem (\d+)\.$/, "The account server answered with error $1."],
  [/^gdy modułu nie ma w sieci dłużej niż (\d+) minut$/, "when a module has been offline for more than $1 minutes"], [/^Włączone\. Ostatnie: (.+)\.$/, (_, t) => `On. Last one: ${enTemu(t)}.`], [/^Włączone\.$/, "On."],
  [/^Włączone są tylko anonimowe statystyki\.( Ostatnio wysłano: (.+)\.)?$/, (_, x, t) => "Only anonymous statistics are on." + (t ? ` Last sent: ${enTemu(t)}.` : "")], [/^\. Ostatnio wysłano: (.+)\.$/, (_, t) => `. Last sent: ${enTemu(t)}.`],
  [/^Z kontem, dla każdego z (\d+) modułów:$/, "With an account, for each of the $1 modules:"], [/^Aktualizować moduły: (.+)\?$/, "Update these modules: $1?"],
  // opis jednego modułu na liście „Co dokładnie jest wysyłane”; nazwa jest osobno (translate="no")
  [/^, .*$/, t => t.replace("płytka nieznana", "unknown board").replace("bez wersji", "no version").replace(", poza siecią", ", offline").replace(", ostrzeżenie", ", warning").replace(", jest ", ", available: ")],
  [/^.+ · .+$/, t => t.split(" · ").map(enNazwa).join(" · ")], [/^(.+), (program ze strony|program domowy|program prywatny|nie wiadomo, skąd program)$/, (_, n, k) => `${enNazwa(n)}, ${EN[k]}`],
  [/^.* z ekranem .*$/, enNazwa],
  // pasek uwag: kilka zdań w jednym napisie
  [/^(Nie mogę pobrać spisu wersji|Nie słyszę sieci modułów|Tryb pokazowy).*$/, t => t.replace("Nie mogę pobrać spisu wersji ze strony projektu (", "Cannot download the version list from the project website (")
    .replace("), więc nie porównam wersji.", "), so versions cannot be compared.").replace("Nie słyszę sieci modułów (UDP", "Cannot hear the module network (UDP").replace("), więc brakuje stanu na żywo.", "), so live status is missing.")
    .replace("Tryb pokazowy: moduły są zmyślone i nic się nie wgrywa.", "Demo: the modules are made up and nothing is installed.")],
];
