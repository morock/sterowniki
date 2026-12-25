"use strict";
// Konta po angielsku: strona powstaje po polsku, a tu tłumaczy się gotowe napisy (całe fragmenty tekstu, nie słowa).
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
const enTemu = t => t.replace(/^teraz$/, "just now").replace(/^jeszcze nigdy$/, "never").replace(/^(\d+) min temu$/, "$1 min ago").replace(/^(\d+) h temu$/, "$1 h ago").replace(/^(\d+) dni temu$/, "$1 days ago");
const EN = {
  "Bociek Konta": "Bociek Accounts", "Konta": "Accounts", "Wczytuję…": "Loading…", "Prywatność": "Privacy", "Strona projektu": "Project website", "Ta strona potrzebuje JavaScriptu.": "This page needs JavaScript.",
  "Zaloguj się": "Log in", "Bez hasła. Wyślemy link, który działa 15 minut i tylko raz.": "No password. We will send you a link that works for 15 minutes and only once.", "Adres e-mail": "Email address",
  "Wyślij link": "Send the link", "Na razie konta zakłada administrator, na zaproszenie.": "For now, accounts are created by the administrator, by invitation.", "Sprawdź pocztę": "Check your email",
  "Jeśli konto": "If the account", "istnieje, link już do niego idzie. Zajrzyj też do spamu.": "exists, the link is on its way. Check your spam folder too.",
  "Serwer nie ma jeszcze poczty: link jest w oknie programu na serwerze.": "The server has no email set up yet: the link is in the program window on the server.", "Wróć": "Back", "Logowanie": "Logging in",
  "Link jest gotowy do użycia na tym urządzeniu.": "The link is ready to use on this device.", "Wejdź": "Continue", "Anuluj": "Cancel",
  "czeka na odbiór w domu": "waiting for your home portal", "przekazane do domu": "passed to your home portal", "aktualizuje się…": "updating…", "zaktualizowany": "updated", "nie udało się, zajrzyj do portalu w domu": "it didn't work, check the portal at home",
  "Aktualizuj": "Update", "do zrobienia w portalu domowym": "can be done in the home portal", "Odłącz": "Unlink", "Moduł": "Module", "Płytka": "Board", "Wersja": "Version", "bez nazwy": "no name", "nie ma go w sieci": "offline",
  "ostrzeżenie, zajrzyj do portalu w domu": "warning, check the portal at home", "Czekam na pierwszy meldunek z portalu domowego.": "Waiting for the first report from the home portal.", "Nie masz jeszcze połączonego domu.": "You have no linked home yet.",
  "Połącz dom": "Link a home", "W portalu domowym otwórz": "In the home portal open", ", wybierz": ", choose", "Połącz z kontem": "Link to an account", "i przepisz kod.": "and type in the code.", "Kod": "Code", "Nazwa domu": "Name of the home",
  "np. Dom, Działka": "e.g. Home, Cabin", "Połącz": "Link", "Serwer usunie spis modułów tego domu. Moduły i portal domowy działają dalej.": "The server will delete this home's list of modules. The modules and the home portal keep working.",
  "Nowe zgłoszenie": "New request", "Nie wpisuj haseł, adresów IP ani kluczy.": "Do not include passwords, IP addresses or keys.", "Temat": "Subject", "Co się dzieje": "What is happening", "Wyślij": "Send", "Moje zgłoszenia": "My requests",
  "Odpowiedź:": "Answer:", "Odpowiedź": "Answer", "Nic tu jeszcze nie ma.": "Nothing here yet.", "Wyloguj": "Log out", "Wyloguj wszystkie urządzenia": "Log out on all devices", "Moje dane": "My data",
  "Wszystko, co serwer o Tobie wie, w jednym pliku.": "Everything the server knows about you, in one file.", "Pobierz": "Download", "Usuń konto": "Delete account",
  "Znikną od razu: adres e-mail, połączone domy i zgłoszenia. Tego nie da się cofnąć.": "Deleted right away: your email address, linked homes and requests. This cannot be undone.", "Wpisz swój adres e-mail": "Type your email address",
  "Brak danych.": "No data.", "Wykres pojawi się po dwóch dniach.": "The chart will appear after two days.", "pracujących modułów": "working modules", "w sieci w ostatniej godzinie": "online in the last hour", "domów z kontem": "homes with an account",
  "domów anonimowych": "anonymous homes", "kont": "accounts", "pobrań plików": "file downloads", "Pracujące moduły, 90 dni": "Working modules, 90 days", "Oprogramowanie": "Software", "Płytki": "Boards", "Pobrania z GitHuba": "Downloads from GitHub",
  "Jeszcze nie pobrane.": "Not fetched yet.", "Liczą się pliki z wydań na GitHubie. Instalacji prosto ze strony i aktualizacji modułów GitHub nie liczy. Pobranie to nie to samo co osoba.":
    "Only files from GitHub releases are counted. GitHub does not count installs straight from the website or module updates. A download is not the same as a person.",
  "Moduł „pracuje”, gdy jego portal domowy zgłosił go w ostatnich 2 dniach. Domów bez portalu albo bez zgody właściciela tu nie widać.":
    "A module is “working” if its home portal reported it in the last 2 days. Homes without a portal or without the owner's consent are not shown here.",
  "Zaproś": "Invite", "Utwórz link": "Create a link", "Domy": "Homes", "Moduły": "Modules", "Założone": "Created", "Ostatnio": "Last seen", "administrator": "administrator", "zablokowane": "blocked", "Odblokuj": "Unblock", "Zablokuj": "Block", "Usuń": "Delete",
  "Nazw domów i modułów użytkowników tu nie ma, tylko liczby.": "Names of users' homes and modules are not shown here, only numbers.", "Dziennik administratora": "Administrator log", "Pusty.": "Empty.", "Działa 15 minut i tylko raz. Wyślij go tej osobie prywatnie.":
    "It works for 15 minutes and only once. Send it to that person privately.", "Gotowe": "Done", "Znikną też jego domy i zgłoszenia. Tego nie da się cofnąć.": "Its homes and requests will be deleted too. This cannot be undone.",
  "Zostanie wylogowane i nie zaloguje się, dopóki go nie odblokujesz.": "It will be logged out and cannot log in until you unblock it.", "Sprawa zamknięta": "Request closed", "Zapisz": "Save", "Nie ma zgłoszeń.": "There are no requests.",
  "Moje moduły": "My modules", "Pomoc": "Help", "Konto": "Account", "Statystyki": "Statistics", "Użytkownicy": "Users", "Zgłoszenia": "Requests", "Pokaz: wszystkie dane są zmyślone.": "Demo: all data is made up.", "Brak połączenia z serwerem.": "No connection to the server.",
  "Za dużo prób. Odczekaj chwilę.": "Too many attempts. Wait a moment.", "Wpisz swój adres e-mail, żeby potwierdzić.": "Type your email address to confirm.", "Link dla innego administratora wysyła się tylko pocztą, ze strony logowania.":
    "A link for another administrator is sent only by email, from the login page.", "Zły numer.": "Wrong number.", "Zaloguj się.": "Log in.", "To może zrobić tylko administrator.": "Only the administrator can do this.",
  "Coś poszło nie tak po stronie serwera.": "Something went wrong on the server.", "Odrzucone: zapytanie spoza strony.": "Rejected: the request did not come from this page.", "Złe zapytanie.": "Bad request.",
  "To nie wygląda na adres e-mail.": "That does not look like an email address.", "Ten link już nie działa. Poproś o nowy.": "This link no longer works. Ask for a new one.", "Nie ma takiego konta.": "There is no such account.",  "Administrator usuwa konto sam, w swoich ustawieniach.": "An administrator deletes the account in their own settings.", "Nie znam takiego polecenia.": "Unknown command.", "Nie ma takiej strony.": "There is no such page.", "To konto jest zablokowane.": "This account is blocked.",
  "To ostatni administrator. Najpierw dodaj drugiego.": "This is the last administrator. Add another one first.", "Konta administratora nie można zablokować.": "An administrator account cannot be blocked.",
  "Zły albo stary kod. Pokaż w portalu domowym nowy.": "Wrong or expired code. Show a new one in the home portal.", "Tego modułu nie można teraz zaktualizować z konta.": "This module cannot be updated from the account right now.",
  "Nie ma takiego domu.": "There is no such home.", "Wpisz temat i opis.": "Enter a subject and a description.", "Najwyżej 10 zgłoszeń dziennie.": "No more than 10 requests a day.", "Nie ma takiego zgłoszenia.": "There is no such request.",
};
const EN_WZORY = [
  [/^(teraz|jeszcze nigdy|\d+ (min|h|dni) temu)$/, enTemu], [/^wersja (\S+)$/, "version $1"], [/^jest (\S+)$/, "$1 is available"],
  [/^((\d+) z (\d+) modułów w sieci, )?ostatni meldunek: (.+)$/, (_, x, a, b, t) => (x ? `${a} of ${b} modules online, ` : "") + "last report: " + enTemu(t)],
  [/^Serwer odpowiedział błędem (\d+)\.$/, "The server answered with error $1."], [/^Zły adres\. Otwórz (.+)$/, "Wrong address. Open $1"], [/^Zaktualizować „(.*)”\?$/, "Update “$1”?"], [/^Odłączyć „(.*)”\?$/, "Unlink “$1”?"],
  [/^Portal domowy wgra wersję (\S+) ze strony projektu\. Moduł uruchomi się ponownie, potrwa to kilka minut\.$/, "The home portal will install version $1 from the project website. The module will restart; this takes a few minutes."],
  [/^(.*, )(zamknięte|otwarte)$/, (_, a, b) => a + (b === "otwarte" ? "open" : "closed")], [/^Pracujące moduły: od (\d+) do (\d+)$/, "Working modules: from $1 to $2"], [/^Nie udało się odświeżyć \((.*)\)\.$/, "Could not refresh ($1)."],
  [/^(.*), razem (\d+)$/, "$1, total $2"], [/^Konta \((\d+)\)$/, "Accounts ($1)"], [/^Na jednym koncie może być najwyżej (\d+) domów\.$/, "One account can have at most $1 homes."], [/^Link dla (.+)$/, "Link for $1"], [/^Usunąć konto (.+)\?$/, "Delete the account $1?"], [/^Zablokować (.+)\?$/, "Block $1?"],
];
