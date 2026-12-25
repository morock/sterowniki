"use strict";
const $ = s => document.querySelector(s);
const esc = t => String(t ?? "").replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
const data = t => t ? new Date(t * 1000).toLocaleDateString(JEZYK, { day: "numeric", month: "short", year: "numeric" }) : "–";
let ja = null, widok = "moduly";

function temu(t) {
  if (!t) return "jeszcze nigdy";
  const s = Math.round(Date.now() / 1000 - t);
  return s < 90 ? "teraz" : s < 3600 ? Math.round(s / 60) + " min temu" : s < 172800 ? Math.round(s / 3600) + " h temu" : Math.round(s / 86400) + " dni temu";
}
async function api(sciezka, tresc) {
  const o = await fetch(sciezka, tresc === undefined ? {} : { method: "POST", headers: { "Content-Type": "application/json", "X-Bociek": "1" }, body: JSON.stringify(tresc) });
  const d = await o.json().catch(() => ({}));
  if (!o.ok) throw Object.assign(new Error(d.blad || "Serwer odpowiedział błędem " + o.status + "."), { kod: o.status });
  return d;
}
function okno(html) { const o = $("#okno"); o.innerHTML = html; if (!o.open) o.showModal(); }
function pytanie(tytul, opis, przycisk, co, klasa = "zle") {
  okno(`<h3>${esc(tytul)}</h3><p>${esc(opis)}</p><p class="blad" role="alert"></p><div class="akcje"><button class="${klasa}" id="tak">${esc(przycisk)}</button><button class="drugi" data-zamknij>Anuluj</button></div>`);
  $("#tak").onclick = async () => { try { await co(); $("#okno").close(); await pokaz(); } catch (e) { $("#okno .blad").textContent = e.message; } };
}
// formularz: wysyła pola, błąd pokazuje pod spodem
function formularz(id, co) {
  const f = $(id); if (!f) return;
  f.onsubmit = async e => {
    e.preventDefault();
    const b = f.querySelector("button:not([type=button])"), z = f.querySelector(".blad");
    b.disabled = true; if (z) z.textContent = "";
    try { await co(Object.fromEntries(new FormData(f)), f); } catch (x) { if (z) z.textContent = x.message; } finally { b.disabled = false; }
  };
}

// ---------------------------------------------------------------- wejście
function logowanie() {
  $("#menu").hidden = true;
  $("#tresc").innerHTML = `<form class="pole waskie" id="f-link"><h2>Zaloguj się</h2>
    <p class="cicho">Bez hasła. Wyślemy link, który działa 15 minut i tylko raz.</p>
    <label>Adres e-mail<input type="email" name="email" autocomplete="email" required maxlength="120"></label><p class="blad" role="alert"></p>
    <div class="akcje"><button>Wyślij link</button></div>
    ${ja.rejestracja === "otwarta" ? "" : `<p><small>Na razie konta zakłada administrator, na zaproszenie.</small></p>`}</form>`;
  formularz("#f-link", async d => {
    await api("/api/link", d);
    $("#tresc").innerHTML = `<div class="pole waskie"><h2>Sprawdź pocztę</h2><p>Jeśli konto <b translate="no">${esc(d.email)}</b> istnieje, link już do niego idzie. Zajrzyj też do spamu.</p>
      ${ja.poczta ? "" : `<p class="cicho">Serwer nie ma jeszcze poczty: link jest w oknie programu na serwerze.</p>`}<div class="akcje"><button class="drugi" id="wroc">Wróć</button></div></div>`;
    $("#wroc").onclick = logowanie;
  });
}
function wejscie(link) {   // programy pocztowe otwierają linki same, dlatego loguje dopiero kliknięcie
  $("#tresc").innerHTML = `<form class="pole waskie" id="f-wejdz"><h2>Logowanie</h2><p>Link jest gotowy do użycia na tym urządzeniu.</p><p class="blad" role="alert"></p><div class="akcje"><button>Wejdź</button></div></form>`;
  formularz("#f-wejdz", async () => { await api("/api/wejdz", { link }); history.replaceState(null, "", "/"); await start(); });
}

// ---------------------------------------------------------------- użytkownik
const ZADANIA = { czeka: "czeka na odbiór w domu", przekazane: "przekazane do domu", praca: "aktualizuje się…", ok: "zaktualizowany", blad: "nie udało się, zajrzyj do portalu w domu" };
const W_TOKU = ["czeka", "przekazane", "praca"];
let odswiez = 0;
function wersja(d, m) {
  const z = m.zadanie ? `<br><small class="${m.zadanie === "blad" ? "ostrz" : ""}">${ZADANIA[m.zadanie] || ""}</small>` : "";
  if (!m.nowsza || W_TOKU.includes(m.zadanie)) return z;
  return `<br><small>jest ${esc(m.nowsza)}</small>${z}${m.mozna && m.online ? `<br><button data-akt="${esc(m.nr)}" data-dom-nr="${d.id}" data-nazwa="${esc(m.nazwa)}" data-nowsza="${esc(m.nowsza)}">Aktualizuj</button>`
    : `<br><small>do zrobienia w portalu domowym</small>`}`;
}
function dom(d) {
  const n = d.moduly.filter(m => m.online).length;
  return `<section class="pole"><div class="gora"><h3 translate="no">${esc(d.nazwa)}</h3><button class="drugi" data-dom="${d.id}" data-nazwa="${esc(d.nazwa)}">Odłącz</button></div>
    <p class="cicho">${d.moduly.length ? `${n} z ${d.moduly.length} modułów w sieci, ` : ""}ostatni meldunek: ${temu(d.ostatnio)}</p>
    ${d.moduly.length ? `<div class="przewin"><table><tr><th>Moduł</th><th>Płytka</th><th>Wersja</th></tr>${d.moduly.map(m => `<tr><td><span class="kropka ${m.online ? "jest" : ""}"></span>${m.nazwa ? `<span translate="no">${esc(m.nazwa)}</span>` : "bez nazwy"}
      ${m.online ? "" : "<br><small>nie ma go w sieci</small>"}${m.ostrzezenie ? `<br><small class="ostrz">ostrzeżenie, zajrzyj do portalu w domu</small>` : ""}</td><td>${esc(m.plytka || "–")}</td><td>${esc(m.wersja || "–")}${wersja(d, m)}</td></tr>`).join("")}</table></div>` : `<p>Czekam na pierwszy meldunek z portalu domowego.</p>`}</section>`;
}
async function moduly() {
  const d = await api("/api/moje");
  $("#tresc").innerHTML = `${d.domy.length ? `<div class="siatka">${d.domy.map(dom).join("")}</div>` : `<p>Nie masz jeszcze połączonego domu.</p>`}
    <h2>Połącz dom</h2><form class="pole" id="f-kod"><p>W portalu domowym otwórz <b>Konto</b>, wybierz <b>Połącz z kontem</b> i przepisz kod.</p>
    <div class="siatka"><label>Kod<input name="kod" required maxlength="12" autocomplete="off" placeholder="ABCD-2345"></label>
    <label>Nazwa domu<input name="nazwa" maxlength="40" placeholder="np. Dom, Działka"></label></div><p class="blad" role="alert"></p><div class="akcje"><button>Połącz</button></div></form>`;
  formularz("#f-kod", async x => { await api("/api/polacz", x); await pokaz(); });
  document.querySelectorAll("[data-akt]").forEach(b => b.onclick = () => pytanie(`Zaktualizować „${b.dataset.nazwa}”?`, `Portal domowy wgra wersję ${b.dataset.nowsza} ze strony projektu. Moduł uruchomi się ponownie, potrwa to kilka minut.`, "Aktualizuj",
    () => api("/api/aktualizuj", { dom: b.dataset.domNr, nr: b.dataset.akt }), ""));
  clearTimeout(odswiez);
  if (d.domy.some(x => x.moduly.some(m => W_TOKU.includes(m.zadanie)))) odswiez = setTimeout(() => {
    if (widok === "moduly" && ja.email && !$("#okno").open && !$("#f-kod")?.matches(":focus-within")) pokaz();
  }, 15000);
  document.querySelectorAll("[data-dom]").forEach(b => b.onclick = () => pytanie(`Odłączyć „${b.dataset.nazwa}”?`, "Serwer usunie spis modułów tego domu. Moduły i portal domowy działają dalej.", "Odłącz",
    () => api("/api/usun-dom", { id: b.dataset.dom })));
}
async function pomoc() {
  const d = await api("/api/moje");
  $("#tresc").innerHTML = `<div class="siatka"><form class="pole" id="f-zglos"><h3>Nowe zgłoszenie</h3><p class="cicho">Nie wpisuj haseł, adresów IP ani kluczy.</p>
    <label>Temat<input name="temat" required maxlength="80"></label><label>Co się dzieje<textarea name="tresc" rows="6" required maxlength="2000"></textarea></label><p class="blad" role="alert"></p><div class="akcje"><button>Wyślij</button></div></form>
    <section class="pole"><h3>Moje zgłoszenia</h3>${d.zgloszenia.map(z => `<p><b translate="no">${esc(z.temat)}</b> <small>${data(z.kiedy)}, ${z.zamkniete ? "zamknięte" : "otwarte"}</small></p><div class="cytat cicho" translate="no">${esc(z.tresc)}</div>
      ${z.odpowiedz ? `<div class="cytat"><b>Odpowiedź:</b> <span translate="no">${esc(z.odpowiedz)}</span></div>` : ""}`).join("") || `<p class="cicho">Nic tu jeszcze nie ma.</p>`}</section></div>`;
  formularz("#f-zglos", async x => { await api("/api/zglos", x); await pokaz(); });
}
function konto() {
  $("#tresc").innerHTML = `<div class="siatka"><section class="pole"><h3 translate="no">${esc(ja.email)}</h3><div class="akcje"><button class="drugi" id="wyjdz">Wyloguj</button><button class="drugi" id="wszedzie">Wyloguj wszystkie urządzenia</button></div></section>
    <section class="pole"><h3>Moje dane</h3><p>Wszystko, co serwer o Tobie wie, w jednym pliku.</p><div class="akcje"><button class="drugi" id="kopia">Pobierz</button></div></section>
    <form class="pole" id="f-usun"><h3>Usuń konto</h3><p>Znikną od razu: adres e-mail, połączone domy i zgłoszenia. Tego nie da się cofnąć.</p>
    <label>Wpisz swój adres e-mail<input name="email" autocomplete="off" required></label><p class="blad" role="alert"></p><div class="akcje"><button class="zle">Usuń konto</button></div></form></div>`;
  const wyjdz = async wszedzie => { await api("/api/wyloguj", { wszedzie }); await start(); };
  $("#wyjdz").onclick = () => wyjdz(false); $("#wszedzie").onclick = () => wyjdz(true);
  $("#kopia").onclick = () => { location.href = "/api/moje-dane"; };
  formularz("#f-usun", async x => { await api("/api/usun-konto", x); await start(); });
}

// ---------------------------------------------------------------- administrator
function slupki(lista, nazwa = x => x.nazwa) {
  const max = Math.max(1, ...lista.map(x => x.ile));
  return lista.map(x => `<div class="slupek"><span translate="no">${esc(nazwa(x))}</span><svg viewBox="0 0 100 12" preserveAspectRatio="none" aria-hidden="true"><rect class="tor" width="100" height="12"/><rect class="pas" width="${100 * x.ile / max}" height="12"/></svg><span>${x.ile}</span></div>`).join("") || `<p class="cicho">Brak danych.</p>`;
}
function wykres(dni) {
  if (dni.length < 2) return `<p class="cicho">Wykres pojawi się po dwóch dniach.</p>`;
  const w = 720, h = 170, l = 34, max = Math.max(4, ...dni.map(d => d.moduly));
  const x = i => l + i * (w - l - 8) / (dni.length - 1), y = v => 18 + (h - 46) * (1 - v / max);
  const os = [0, Math.round(max / 2), max].map(v => `<line x1="${l}" x2="${w - 8}" y1="${y(v)}" y2="${y(v)}"/><text x="${l - 6}" y="${y(v) + 4}" text-anchor="end">${v}</text>`).join("");
  const krotko = d => new Date(d + "T12:00").toLocaleDateString(JEZYK, { day: "numeric", month: "short" });
  return `<svg class="wykres" viewBox="0 0 ${w} ${h}" role="img" aria-label="Pracujące moduły: od ${dni[0].moduly} do ${dni.at(-1).moduly}">${os}<path d="${dni.map((d, i) => (i ? "L" : "M") + x(i).toFixed(1) + " " + y(d.moduly).toFixed(1)).join("")}"/>
    <text x="${l}" y="${h - 6}">${krotko(dni[0].dzien)}</text><text x="${w - 8}" y="${h - 6}" text-anchor="end">${krotko(dni.at(-1).dzien)}</text></svg>`;
}
async function statystyki() {
  const { statystyki: s, pobrania: p } = await api("/api/admin");
  const razem = p.wydania.reduce((a, w) => a + w.razem, 0);
  $("#tresc").innerHTML = `<div class="liczby">${[[s.moduly, "pracujących modułów"], [s.online, "w sieci w ostatniej godzinie"], [s.domy, "domów z kontem"], [s.anonimowe, "domów anonimowych"], [s.konta, "kont"], [p.kiedy ? razem : "–", "pobrań plików"]]
      .map(([n, t]) => `<div class="pole"><b>${n}</b><small>${t}</small></div>`).join("")}</div>
    <h2>Pracujące moduły, 90 dni</h2><div class="pole">${wykres(s.dni)}</div>
    <div class="siatka"><section><h2>Oprogramowanie</h2><div class="pole">${slupki(s.wersje, x => x.program + " " + x.wersja)}</div></section>
    <section><h2>Płytki</h2><div class="pole">${slupki(s.plytki)}</div></section></div>
    <h2>Pobrania z GitHuba</h2><div class="pole">${p.blad ? `<p class="ostrz">Nie udało się odświeżyć (${esc(p.blad)}).</p>` : ""}
    ${p.wydania.map(w => `<h3><span translate="no">${esc(w.wersja)}</span> <small>${esc(w.data)}, razem ${w.razem}</small></h3>${slupki(w.pliki)}<br>`).join("") || `<p class="cicho">Jeszcze nie pobrane.</p>`}
    <p><small>Liczą się pliki z wydań na GitHubie. Instalacji prosto ze strony i aktualizacji modułów GitHub nie liczy. Pobranie to nie to samo co osoba.</small></p></div>
    <p><small>Moduł „pracuje”, gdy jego portal domowy zgłosił go w ostatnich 2 dniach. Domów bez portalu albo bez zgody właściciela tu nie widać.</small></p>`;
}
async function konta() {
  const d = await api("/api/admin");
  $("#tresc").innerHTML = `<form class="pole" id="f-zapros"><h3>Zaproś</h3><div class="siatka"><label>Adres e-mail<input type="email" name="email" required maxlength="120"></label></div><p class="blad" role="alert"></p><div class="akcje"><button>Utwórz link</button></div></form>
    <h2>Konta (${d.konta.length})</h2><div class="pole przewin"><table><tr><th>E-mail</th><th class="l">Domy</th><th class="l">Moduły</th><th>Założone</th><th>Ostatnio</th><th></th></tr>
    ${d.konta.map(k => `<tr><td><span translate="no">${esc(k.email)}</span>${k.admin ? "<br><small>administrator</small>" : ""}${k.blokada ? `<br><small class="ostrz">zablokowane</small>` : ""}</td><td class="l">${k.domy}</td><td class="l">${k.moduly}</td><td>${data(k.utworzone)}</td><td>${k.ostatnio ? temu(k.ostatnio) : "–"}</td>
      <td>${k.admin ? "" : `<button class="drugi" data-konto="${k.id}" data-co="${k.blokada ? "odblokuj" : "zablokuj"}" data-email="${esc(k.email)}">${k.blokada ? "Odblokuj" : "Zablokuj"}</button> <button class="zle" data-konto="${k.id}" data-co="usun" data-email="${esc(k.email)}">Usuń</button>`}</td></tr>`).join("")}</table></div>
    <p><small>Nazw domów i modułów użytkowników tu nie ma, tylko liczby.</small></p>
    <h2>Dziennik administratora</h2><div class="pole przewin"><table>${d.dziennik.map(x => `<tr><td>${temu(x.kiedy)}</td><td translate="no">${esc(x.kto)}</td><td translate="no">${esc(x.co)}</td></tr>`).join("") || `<tr><td class="cicho">Pusty.</td></tr>`}</table></div>`;
  formularz("#f-zapros", async (x, f) => {
    const { link } = await api("/api/admin/zapros", x); f.reset(); await pokaz();
    okno(`<h3>Link dla ${esc(x.email)}</h3><p>Działa 15 minut i tylko raz. Wyślij go tej osobie prywatnie.</p><p translate="no"><code>${esc(link)}</code></p><div class="akcje"><button data-zamknij>Gotowe</button></div>`);
  });
  document.querySelectorAll("[data-konto]").forEach(b => b.onclick = () => {
    const { konto: id, co, email } = b.dataset, wyslij = () => api("/api/admin/konto", { id, co });
    if (co === "odblokuj") return wyslij().then(pokaz);
    pytanie(co === "usun" ? `Usunąć konto ${email}?` : `Zablokować ${email}?`, co === "usun" ? "Znikną też jego domy i zgłoszenia. Tego nie da się cofnąć." : "Zostanie wylogowane i nie zaloguje się, dopóki go nie odblokujesz.", co === "usun" ? "Usuń" : "Zablokuj", wyslij);
  });
}
async function zgloszenia() {
  const d = await api("/api/admin");
  $("#tresc").innerHTML = d.zgloszenia.map(z => `<form class="pole" data-zgl="${z.id}"><div class="gora"><h3 translate="no">${esc(z.temat)}</h3><small>${esc(z.email)}, ${data(z.kiedy)}, ${z.zamkniete ? "zamknięte" : "otwarte"}</small></div>
    <div class="cytat" translate="no">${esc(z.tresc)}</div><label>Odpowiedź<textarea name="tresc" rows="3" maxlength="2000" translate="no">${esc(z.odpowiedz)}</textarea></label>
    <label><input type="checkbox" name="zamknij" ${z.zamkniete ? "checked" : ""}>Sprawa zamknięta</label><p class="blad" role="alert"></p><div class="akcje"><button>Zapisz</button></div></form><br>`).join("") || `<p class="pusto">Nie ma zgłoszeń.</p>`;
  document.querySelectorAll("[data-zgl]").forEach(f => { f.id = "z" + f.dataset.zgl; formularz("#" + f.id, async x => { await api("/api/admin/odpowiedz", { id: f.dataset.zgl, tresc: x.tresc, zamknij: !!x.zamknij }); await pokaz(); }); });
}

// ---------------------------------------------------------------- całość
const WIDOKI = { moduly: ["Moje moduły", moduly], pomoc: ["Pomoc", pomoc], konto: ["Konto", konto], statystyki: ["Statystyki", statystyki, 1], konta: ["Użytkownicy", konta, 1], zgloszenia: ["Zgłoszenia", zgloszenia, 1] };
async function pokaz(w) {
  if (w) widok = w;
  $("#menu").hidden = false;
  $("#menu").innerHTML = Object.entries(WIDOKI).filter(([, x]) => !x[2] || ja.admin).map(([k, x]) => `<button data-widok="${k}" ${k === widok ? 'aria-current="page"' : ""}>${x[0]}</button>`).join("");
  try {
    await WIDOKI[widok][1]();
    if (ja.demo) $("#tresc").insertAdjacentHTML("afterbegin", `<p class="pole uwaga">Pokaz: wszystkie dane są zmyślone.</p>`);
  } catch (e) { if (e.kod === 401) return start(); $("#tresc").innerHTML = `<p class="blad" role="alert">${esc(e.message)}</p>`; }
}
async function start() {
  try { ja = await api("/api/ja"); } catch { $("#tresc").innerHTML = `<p class="blad" role="alert">Brak połączenia z serwerem.</p>`; return; }
  $("#wersja").textContent = "wersja " + ja.wersja;
  const link = location.hash.match(/^#wejdz=([\w-]{20,})$/);
  if (link) return wejscie(link[1]);
  if (!ja.email) return logowanie();
  if (WIDOKI[widok][2] && !ja.admin) widok = "moduly";
  await pokaz();
}
document.addEventListener("click", e => {
  const b = e.target.closest("button"); if (!b) return;
  if (b.dataset.widok) pokaz(b.dataset.widok);
  if ("zamknij" in b.dataset) $("#okno").close();
});
$("#jezyk").textContent = JEZYK === "pl" ? "English" : "Polski";
$("#jezyk").onclick = jezykZmien;
if (JEZYK !== "pl") $("#prywatnosc").href = "/privacy";
addEventListener("hashchange", start);
start();
