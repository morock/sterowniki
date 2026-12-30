// =====================================================================
//  Obudowa CYD (ESP32-2432S028) + moduł UPS 15W z koszykiem 2x18650
//  Części: PRZÓD, ŚRODEK (przegroda), KOMORA, KLAPKA, POPYCHACZE, WZORNIK
//  Skręcanie: 11x M3x10 (4 ekran, 4 komora, 2 moduł, 1 klapka)
//
//  Układ współrzędnych (środek płytki CYD = 0,0), jak w cyd_obudowa.scad:
//    +X = USB,  -X = antena,  -Y = karta SD i złącza IO (dół),  +Y = głośnik
//    Z=0 tył płytki CYD, +Z w stronę ekranu
//  Moduł leży za płytką: elementy w stronę ekranu, ogniwa do tyłu, USB-C na +X.
// =====================================================================
use <cyd_obudowa.scad>   // tylko makieta plytka()

/* [Co pokazać] */
czesc = "zlozenie"; // [zlozenie, rozstrzelone, przekroj, przod, srodek, komora, klapka, popychacze, ogony30, ogony45, ogony60, wzornik, kolizja]
test  = 0;          // dla czesc="kolizja": numer testu 0..8
ogony = 30;         // [0, 30, 45, 60] które ogony pokazać (0 = bez)
ustaw = 0;          // [0, 30, 45, 60, 90] podgląd ustawienia na stole: odchylenie w stopniach

/* [Moduł UPS - SPRAWDŹ SUWMIARKĄ] */
mod_dl     = 88.6;  // długość płytki            (potwierdzone: grafika sprzedawcy)
mod_sz     = 42.5;  // szerokość płytki          (potwierdzone: grafika sprzedawcy)
mod_gr     = 1.6;   // grubość płytki            (oszacowane)
mod_wys    = 30;    // całość: ogniwa+płytka+kondensatory (podane przez użytkownika)
mod_tyl    = 22.4;  // ogniwa/koszyk + płytka, bez kondensatorów (opis aukcji)
mod_otw_x  = 2.5;   // środek otworu od krawędzi przy UPS+/- (oszacowane ze zdjęcia)
mod_otw_xu = 2.0;   // środek otworu od krawędzi przy USB-C  (oszacowane ze zdjęcia)
mod_otw_y  = 2.5;   // środek otworu od długiej krawędzi  (oszacowane ze zdjęcia)
mod_otw_d  = 3.0;   // średnica otworów          (oszacowane ze zdjęcia)
kosz_usb   = 4.4;   // tylko makieta: od krawędzi przy USB-C do koszyka
kosz_ups   = 2.5;   // tylko makieta: od krawędzi przy UPS+/- do koszyka
polka_ups  = 1.4;   // ile płytki leży na półce od strony UPS (minus ogniw), bez śrub
zaczep_ups = 0.5;   // zaczep nad krawędzią płytki od strony UPS
scianka_usb = 0.6;  // ścianka słupka między otworem śruby a koszykiem (strona USB-C)
kosz_sz    = 41;    // szerokość koszyka         (oszacowane ze zdjęcia)
usbc_y     = 0;     // przesunięcie USB-C od osi płytki   (oszacowane: na środku)
usbc_wys   = 3.2;   // wysokość gniazda USB-C nad płytką  (typowa)
usbc_wyst  = 0.8;   // ile gniazdo wystaje za krawędź     (oszacowane)

/* [Wymiary obudowy] */
skala     = 1;      // skala wydruku (1 = wymiar nominalny)
scianka   = 2.4;
przod_gr  = 2.0;
luz       = 0.5;
luz_lcd   = 0.3;
luz_zamka = 0.15;
glebokosc = 6;      // miejsce między płytką CYD a przegrodą
przegr_gr = 2.4;    // grubość przegrody
luz_el    = 5;      // wolne miejsce nad kondensatorami modułu (głośniczek, mała płytka, przewody)
luz_ogn   = 0.8;    // między ogniwami a klapką
kl_gr     = 2.2;    // grubość klapki
kl_luz    = 0.25;   // luz klapki na stronę
noga_h    = 8;      // wysokość nóżek (miejsce na kartę SD i kable)
kat_odch  = 30;     // odchylenie do tyłu po oparciu na ściętych tylnych krawędziach nóżek
sciecie_dl = 11.9;  // ile od tyłu nóżki zaczyna się ścięcie
ogon_l    = 12;     // długość ogonów 30 stopni (stabilniej przy dotykaniu ekranu)
ogon45_l  = 14.5;   // długość ogonów 45 stopni
ogon45_dl = 0.9;    // ile przed tyłem obudowy zaczyna się skos ogonów 45 stopni
ogon60_l  = 16;     // długość ogonów 60 stopni
ogon_kolek = 0.15;  // luz kołka ogona na stronę (mniej = ciaśniej)
zapas_usb = 3.5;    // dodatkowe miejsce po stronie USB (wtyczka zasilania P1)

/* [Śruby M3] */
sruba_otwor = 3.4;
sruba_pilot = 2.6;
sruba_leb   = 6.0;
sruba_l     = 10;

/* [Okno ekranu] */
okno_x  = 60;
okno_y  = 46;
okno_dx = -2.5;

/* [Hidden] */
$fn = 48;
e = 0.01;
pcb_z  = 1.6;
otwory = [for (x = [-39, 39], y = [-21, 21]) [x, y]];
lcd_h  = 3.5;
// wnętrze
ix0 = -43 - 1;
ix1 = 43 + luz + zapas_usb;
iy  = 25 + luz;
r_wew = 2;
zakl_h  = 2.0;
zakl_gr = (scianka - luz_zamka)/2;
// poziomy Z, od przodu do tyłu
z_ramka = pcb_z + lcd_h + luz_lcd;
z_gora  = z_ramka + przod_gr;
z_dno   = -glebokosc;                  // przegroda od strony CYD
z_prz   = z_dno - przegr_gr;           // przegroda od strony modułu
z_mg    = z_prz - luz_el - (mod_wys - mod_tyl);  // płytka modułu, strona elementów
z_md    = z_mg - mod_gr;               // płytka modułu, strona koszyka
z_ogn   = z_mg - mod_tyl;              // koniec koszyka / ogniw
z_kl    = z_ogn - luz_ogn;             // klapka od środka
z_tyl   = z_kl - kl_gr;                // tył obudowy
z_fl    = z_kl + 1.8;                  // dno komory od środka
sciecie_z = z_tyl + sciecie_dl;
ogon45_z  = z_tyl + ogon45_dl;
// moduł w rzucie
mx1 = ix1 - 0.6 - usbc_wyst;
mx0 = mx1 - mod_dl;
my0 = -iy + 0.4;
my1 = my0 + mod_sz;
myc = (my0 + my1)/2;
mod_otw = [for (y = [my0 + mod_otw_y, my1 - mod_otw_y]) [mx1 - mod_otw_xu, y]];   // śruby tylko od strony USB-C
kx0 = mx0 + polka_ups;                                         // wnęka na koszyk
kx1 = mx1 - mod_otw_xu - sruba_pilot/2 - scianka_usb;
z_usbc = z_mg + usbc_wys/2;
// śruby komory: 2 u góry (w kanale nad modułem), 2 w nóżkach
wkr_gora = [[-20, 21.8], [23, 21.8]];
nogi_x   = [ix0 - scianka + 5, ix1 + scianka - 5];
noga_y   = -iy - scianka - noga_h;
wkr_dol  = [for (x = nogi_x) [x, noga_y + 4.2]];
wkr_podpora = 4.4;                     // materiał pod łbem
// klapka
ox0 = kx0;                             // otwór na koszyk
ox1 = kx1;
oy0 = myc - kosz_sz/2 - 0.35;
oy1 = myc + kosz_sz/2 + 0.25;
kl_f = 0.8;                            // skos krawędzi klapki
jezyk = [myc - 8, myc + 8];
kl_sr = [ox1 + 2.7, myc];

// ---------- pomocnicze ----------
module kostka(x0, x1, y0, y1, z0, z1) { translate([x0, y0, z0]) cube([x1 - x0, y1 - y0, z1 - z0]); }
module walec(p, d, z0, z1, d2 = undef) {
    translate([p[0], p[1], z0]) cylinder(d1 = d, d2 = is_undef(d2) ? d : d2, h = z1 - z0);
}
// obrys wnętrza powiększony o g
module blok(g, z0, z1) {
    r = r_wew + g;
    translate([(ix0 + ix1)/2, 0, z0]) linear_extrude(z1 - z0)
        offset(r) square([ix1 - ix0 + 2*(g - r), 2*(iy + g - r)], center = true);
}
module szczelina_y(x, z0, z1, ys) { kostka(x - 1, x + 1, min(ys), max(ys), z0, z1); }
// mostki schodkowe pod łbem (druk dnem w dół, bez podpór)
module gniazdo(p, z0, z1, d) {
    walec(p, d, z0, z1);
    translate([p[0], p[1], z1 - e]) {
        linear_extrude(0.2 + e) intersection() { circle(d = d); square([sruba_otwor, d], center = true); }
        linear_extrude(0.4 + e) square(sruba_otwor, center = true);
    }
}
module nozka(x, z0, z1) {
    translate([x, 0, z0]) linear_extrude(z1 - z0) {
        offset(2) translate([-3, noga_y + 2]) square([6, 4]);
        translate([-5, noga_y + 3]) square([10, noga_h]);
    }
}

// ścięcie tylnych krawędzi nóżek
module sciecie(kat = kat_odch, z0 = sciecie_z) {   // obszar poniżej skośnej płaszczyzny
    translate([-100, 0, 0]) rotate([90, 0, 90]) linear_extrude(200)
        polygon([[noga_y, z0], [noga_y + 40*tan(kat), z0 - 40], [noga_y - 20, z0 - 40], [noga_y - 20, z0]]);
}

// ---------- PRZÓD ----------
module przod() {
    faza = 0.8;
    difference() {
        union() {
            difference() {
                union() {
                    blok(scianka, pcb_z, z_gora - faza);
                    hull() {
                        blok(scianka, z_gora - faza - e, z_gora - faza);
                        blok(scianka - faza, z_gora - e, z_gora);
                    }
                }
                blok(0, pcb_z - 1, z_ramka);
                blok(zakl_gr + luz_zamka, pcb_z - 1, pcb_z + zakl_h + 0.2);
            }
            difference() {   // osłona czujnika przed światłem ekranu
                kostka(-43.2, -35.8, -18.9, -9.1, pcb_z + 0.2, z_ramka + e);
                kostka(-42, -37, -17.7, -10.3, pcb_z - 1, z_ramka + 1);
            }
            for (p = otwory) walec(p, 7, pcb_z, z_ramka + e);
        }
        hull() {   // okno ekranu ze skosem
            translate([okno_dx, 0, z_ramka - 1]) linear_extrude(1.6) square([okno_x, okno_y], center = true);
            translate([okno_dx, 0, z_gora]) linear_extrude(e)
                square([okno_x + 2*(przod_gr - 0.6), okno_y + 2*(przod_gr - 0.6)], center = true);
        }
        for (p = otwory) {
            walec(p, sruba_pilot, pcb_z - 1, z_gora - 0.8);
            walec(p, sruba_pilot + 0.8, pcb_z - e, pcb_z + 0.4, sruba_pilot);
        }
        walec([-39.5, -14], 3, z_ramka - 1, z_gora + 1);
        walec([-39.5, -14], 3, z_gora - 1, z_gora + e, 5);
        kostka(ix1 - 0.5, ix1 + scianka + 1, -16, 15, pcb_z - 1, 3.6);   // miejsce na obudowę wtyczki USB
    }
}

// ---------- ŚRODEK (wanienka CYD + przegroda) ----------
led = [-12.5, -14];
sw  = [[-33.65, 20.2], [-29.65, 20.2]];   // RST, BOOT
pop_y = [18.9, 22.3];                     // grubość popychaczy w Y
pop_w = 2.0;                              // szerokość końcówki

module przelotka(p) {
    d = sruba_leb + 3.2;
    xn = p.x > 0 ? ix1 + 0.4 : ix0 - 0.4;
    yn = p.y > 0 ? iy + 0.4 : -iy - 0.4;
    difference() {
        union() {
            hull() {
                walec(p, d, z_dno - e, -1.2);
                kostka(min(p.x, xn), max(p.x, xn), min(p.y, yn), max(p.y, yn), z_dno - e, -1.2);
            }
            walec(p, d, -1.2 - e, 0, 6.6);
        }
        if (p.x < 0 && p.y > 0) {   // miejsce na popychacz i przycisk RESET
            kostka(-35.1, -30, 10, 27, z_dno, 1);
            kostka(-35.8, -30, 16, 27, -4.2, 1);
        }
        if (p.x > 0 && p.y > 0)     // wtyczka P1 (Serial)
            kostka(37, ix1 + 1, 3, 15.5, z_dno - 1, 1);
    }
}

module osl_led() {   // tunel światła diody RGB w stronę dolnej ścianki
    for (x = [led.x - 4.4, led.x + 3.2]) {
        kostka(x, x + 1.2, -19.5, led.y + 4.4, z_dno - e, -0.9);
        kostka(x, x + 1.2, -iy - 0.4, -19.4, z_dno - e, -4);
    }
    kostka(led.x - 4.4, led.x + 4.4, led.y + 3.2, led.y + 4.4, z_dno - e, -0.9);
    translate([led.x - 3.6, 0, 0]) rotate([90, 0, 90]) linear_extrude(7.2)   // skos odbijający
        polygon([[led.y + 3.6, z_dno - e], [led.y + 3.6, -2.2], [led.y + 3.2, -2.2], [led.y - 0.6, z_dno - e]]);
}

module srodek() {
    z1 = pcb_z + zakl_h + 1;
    difference() {
        union() {
            difference() {
                union() {
                    blok(scianka, z_prz, pcb_z);
                    blok(zakl_gr, pcb_z - e, pcb_z + zakl_h);
                    for (x = nogi_x) nozka(x, z_prz, pcb_z);
                }
                blok(0, z_dno, z1);
            }
            for (p = otwory) przelotka(p);
            for (p = wkr_gora) walec(p, 6.8, z_dno - e, -2.9);
            osl_led();
        }
        for (p = otwory) {                         // śruby ekranu
            walec(p, sruba_otwor, z_prz - 1, 1);
            gniazdo(p, z_prz - 1, -4, sruba_leb);
        }
        for (p = wkr_gora) walec(p, sruba_pilot, z_prz - 1, 0);
        for (p = wkr_dol)  walec(p, sruba_pilot, z_prz - 1, 0);
        for (p = concat(wkr_gora, wkr_dol)) walec(p, sruba_pilot + 0.8, z_prz - e, z_prz + 0.4, sruba_pilot);
        difference() {                             // rowek na zakładkę komory
            blok(1.25, z_prz - 1, z_prz + 1.5);
            blok(-0.2, z_prz - 2, z_prz + 2);
        }
        kostka(ix1 - 1, ix1 + scianka + 1, -16, 15, z_dno + 0.2, z1);          // USB płytki + Serial
        kostka(-3.8, 13.6, -iy - scianka - 1, -iy + 1, -2.8, z1);              // karta SD
        for (x = [-27.8, -11.8])
            kostka(x - 5.5, x + 5.5, -iy - scianka - 1, -iy + 1, -4.5, z1);    // IO
        kostka(led.x - 3.2, led.x + 3.2, -iy - scianka - 1, -iy + 1, z_dno + 0.1, -4);   // światło LED
        kostka(9.2, 18.2, 18.5, 25.2, z_prz - 1, z_dno + 1);                   // wtyczka głośnika
        kostka(36, ix1 - 0.6, 3.5, 14.5, z_prz - 1, z_dno + 1);                // przewody 5 V do P1
        for (x = [25, 30]) kostka(x, x + 1.8, 7, 11, z_prz - 1, z_dno + 1);    // opaska na przewód
        for (p = sw) kostka(p.x - pop_w/2 - 0.3, p.x + pop_w/2 + 0.3, pop_y[0] - 0.3, pop_y[1] + 0.3, z_prz - 1, z_dno + 1);
        for (x = [-13 : 4 : 7]) szczelina_y(x, z_dno + 0.6, -0.8, [iy - 1, iy + scianka + 1]);   // wentylacja CYD
    }
}

// ---------- KOMORA na moduł ----------
module klapka_bryla(g) {   // g = powiększenie (luz w otworze)
    hull() {
        kostka(ox0 - kl_f - g, ox1 + kl_f + g, oy0 - kl_f - g, oy1 + kl_f + g, z_tyl - (g > 0 ? 1 : 0), z_kl - kl_f);
        kostka(ox0 - g, ox1 + g, oy0 - g, oy1 + g, z_kl - kl_f, z_kl + g);
    }
    // języczek ze skosem, wchodzi pod krawędź dna
    hull() {
        kostka(ox0 - kl_f - g, ox0 + 2, jezyk[0] - g, jezyk[1] + g, z_tyl - (g > 0 ? 1 : 0), z_tyl + 0.3);
        kostka(ox0 - kl_f - 1.9 - g, ox0 + 2, jezyk[0] - g, jezyk[1] + g, z_kl - e, z_kl + g);
    }
    // ucho na śrubę z łbem schowanym w klapce
    kostka(ox1 - 1, kl_sr[0] + 3.3 + g, myc - 8 - g, myc + 8 + g, z_tyl - (g > 0 ? 1 : 0), z_kl + g);
    hull() {
        kostka(ox1 + (g > 0 ? -1 : 0.2), kl_sr[0] + 3.3 + g, myc - 6.5 - g, myc + 6.5 + g, z_kl - e, z_kl);
        kostka(ox1 + (g > 0 ? -1 : 0.2), kl_sr[0] + 3.3 + g, myc - 1.5 - g, myc + 1.5 + g, z_kl + 5 - e, z_kl + 5 + g);   // dach 45 stopni, bez płaskiego zwisu
    }
}

module popychacz(nr, luzp = 0) {   // 0 = RST, 1 = BOOT
    p  = sw[nr];
    s  = nr == 0 ? -1 : 1;                     // strona, w którą poszerza się główka
    xi = p.x - s*1.15;                         // krawędź główki od strony sąsiada
    function rx(a, b) = [min(a, b), max(a, b)];
    g  = rx(xi, xi + s*5.6);
    k  = rx(xi - s*0.2, xi + s*6.3);
    z0 = -5.2;                                 // 0,5 mm przed przyciskiem
    module b(x, za, zb, d = 0) kostka(x[0] - d, x[1] + d, pop_y[0] - d, pop_y[1] + d, za, zb);
    if (luzp > 0) b(g, z_tyl - 1, z_fl + 1, luzp);
    else {
        b([p.x - pop_w/2, p.x + pop_w/2], z_fl, z0);
        b(g, z_tyl + 0.6, z_fl + 1);          // główka schowana, można kłaść na plecach
        b(k, z_fl + 0.1, z_fl + 2.6);
        b(rx(p.x - s*pop_w/2, p.x + s*2.6), z_fl + 2, z_prz - 3);   // usztywnienie
    }
}

module napis(x, y, t) {
    translate([x, y, z_tyl + 0.3]) rotate([180, 0, 0]) linear_extrude(1)
        text(t, size = 2.3, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
}

module komora() {
    faza = 0.8;
    zk = z_mg + 1;                       // dolna krawędź szczelin
    difference() {
        union() {
            difference() {
                union() {
                    hull() {
                        blok(scianka - faza, z_tyl, z_tyl + e);
                        blok(scianka, z_tyl + faza, z_tyl + faza + e);
                    }
                    blok(scianka, z_tyl + faza, z_prz);
                    blok(1.0, z_prz - e, z_prz + 1.2);          // zakładka
                    for (x = nogi_x) nozka(x, z_tyl, z_prz);
                }
                blok(0, z_fl, z_prz + 2);
            }
            // słupki pod rogi modułu
            for (ys = [[-iy - 0.4, my0 + 7], [my1 - 7, my1 + 0.3]]) {
                kostka(ix0 - 0.4, kx0, ys[0], ys[1], z_fl - e, z_md);                       // półka (minus)
                kostka(ix0 - 0.4, mx0 + zaczep_ups, ys[0], ys[1], z_mg + 0.3, z_mg + 1.8);  // zaczep nad płytką
                kostka(kx1, ix1 + 0.4, ys[0], ys[1], z_fl - e, z_md);                       // słupek śruby (plus)
            }
            // słupek śruby klapki
            kostka(ox1, ix1 + 0.4, myc - 7, myc + 7, z_fl - e, z_kl + 13);
            // kolumny śrub komory
            for (p = wkr_gora) kostka(p.x - 4.3, p.x + 4.3, 17.6, iy + 0.4, z_fl - e, z_prz);
        }
        // otwór na ogniwa i klapka
        kostka(ox0, ox1, oy0, oy1, z_tyl - 1, z_fl + 1);
        klapka_bryla(kl_luz);
        kostka(ox0 - kl_f - 1.9 - kl_luz, ox0 + 1, jezyk[0] - kl_luz, jezyk[1] + kl_luz, z_kl, z_fl + 1);
        walec(kl_sr, sruba_pilot, z_kl - 1, z_kl + 12);
        sciecie();
        kolek();                        // gniazdo ogonów
        // moduł
        for (p = mod_otw) {
            walec(p, sruba_pilot, z_md - 11, z_md + 1);
            walec(p, sruba_pilot + 0.8, z_md - 0.4, z_md + e, sruba_pilot + 0.8);
        }
        translate([0, myc + usbc_y, z_usbc]) rotate([90, 0, 90]) translate([0, 0, ix1 - 1])
            linear_extrude(scianka + 2) offset(2.5) square([8.5, 3.5], center = true);
        // śruby łączące ze środkiem
        for (p = concat(wkr_gora, wkr_dol)) {
            walec(p, sruba_otwor, z_prz - 10, z_prz + 2);
            gniazdo(p, z_tyl - 1, z_prz - wkr_podpora, 6.4);
        }
        // popychacze i przewód głośnika
        for (i = [0, 1]) popychacz(i, 0.3);
        kostka(9.2, 18.2, 18.5, 25.2, z_tyl - 1, z_fl + 1);
        napis(-35.8, 25, "RST");
        napis(-27.6, 25, "BOOT");
        // wentylacja: wlot od dołu, wylot u góry (po prawej widać diody ładowania)
        for (x = [-31 : 4 : 34]) szczelina_y(x, zk, z_prz - 1.4, [-iy - scianka - 1, -iy + 1]);
        for (x = [-13 : 4 : 8])  szczelina_y(x, zk, z_prz - 1.4, [iy - 1, iy + scianka + 1]);
        for (x = [30 : 4 : 42])  szczelina_y(x, zk, z_prz - 1.4, [iy - 1, iy + scianka + 1]);
        for (y = [-16 : 4 : 12]) kostka(ix0 - scianka - 1, ix0 + 1, y - 1, y + 1, zk, z_prz - 1.4);
    }
}

// ---------- KLAPKA ----------
module klapka() {
    difference() {
        klapka_bryla(0);
        walec(kl_sr, sruba_otwor, z_tyl - 1, z_kl + 4);
        gniazdo(kl_sr, z_tyl - 1, z_tyl + 3.1, 6.4);
        for (x = [-28 : 8 : 28], y = [myc - 10, myc + 10])   // odpowietrzenie ogniw
            kostka(x - 2.5, x + 2.5, y - 0.9, y + 0.9, z_tyl - 1, z_kl + 1);
    }
}

// ---------- OGONY (opcjonalne, wtykane w otwory śrub w nóżkach) ----------
// gniazdo w pełnym narożniku komory; g = zmniejszenie kołka
gniazdo_x = ix1 - 1.4;     // jedno gniazdo, po stronie USB-C
module kolek(g = 0) {      // g > 0: kołek (mniejszy, ze skosem od spodu do druku), g = 0: gniazdo
    x = gniazdo_x; y = -22; w = 2.3 - g; h = 2.9 - g;
    module prz(d) polygon([[x - w + d, y + h - d], [x + w - d, y + h - d], [x + w - d, y - h + w], [x, y - h + d], [x - w + d, y - h + w]]);
    if (g > 0) hull() {
        translate([0, 0, z_tyl - 1]) linear_extrude(8.2) prz(0);
        translate([0, 0, z_tyl - 1]) linear_extrude(9) prz(0.5);
    }
    else translate([0, 0, z_tyl - 1]) linear_extrude(9.5) translate([x, y]) square([2*w, 2*h], center = true);
}
module ogon(nr, kat = 30) {
    x = nogi_x[nr]; s = nr == 0 ? -1 : 1;
    xw = nr == 0 ? ox0 - kl_f - 0.8 : ox1 + kl_f + 0.8;      // omija klapkę baterii
    zo = z_tyl - (kat == 45 ? ogon45_l : ogon_l);
    difference() {
        union() {
            kostka(x - 5, x + 5, noga_y, -iy - scianka + 1, zo, z_tyl - 0.15);
            kostka(min(xw, x + s*5), max(xw, x + s*5), noga_y, -iy + 7, zo, z_tyl - 0.15);
            if (kat == 45) intersection() {      // wypełnia miejsce po ścięciu 30 stopni
                nozka(x, z_tyl - 0.2, sciecie_z - 3);
                translate([0, -0.2, 0]) sciecie();
            }
        }
        if (kat == 45) sciecie(45, ogon45_z); else sciecie();
    }
}
// 60 stopni: wysoki klin za plecami, drukowany na boku (zewnętrzną stroną w dół)
module ogon60(nr) {
    y0 = noga_y + (sciecie_z - z_tyl)*tan(kat_odch);   // tylna krawędź ściętej nóżki
    h  = ogon60_l*tan(60);
    translate([nogi_x[nr] - 4, 0, 0]) rotate([90, 0, 90]) linear_extrude(8) profil60();
}
module profil60() {
    y0 = noga_y + (sciecie_z - z_tyl)*tan(kat_odch);
    h  = ogon60_l*tan(60);
    polygon([[y0, z_tyl - 0.15], [y0 + h, z_tyl - ogon60_l], [y0 + h + 5, z_tyl - ogon60_l], [y0 + h + 12, z_tyl - 0.15]]);
}
// Ogony to jeden element: dwie stopki połączone poprzeczką, trzymany kołkiem po stronie USB-C.
module ogony(kat) {
    if (kat == 60) {
        ogon60(0); ogon60(1);
        intersection() {
            translate([nogi_x[0] - 4, 0, 0]) rotate([90, 0, 90]) linear_extrude(nogi_x[1] - nogi_x[0] + 8) profil60();
            kostka(-100, 100, -26, -16, -100, z_tyl - 1.5);
        }
        kolek(ogon_kolek);
    } else if (kat > 0) {
        ogon(0, kat); ogon(1, kat);
        difference() {
            kostka(nogi_x[0] - 4, nogi_x[1] + 4, -26, -16, z_tyl - (kat == 45 ? ogon45_l : ogon_l), z_tyl - 0.15);
            if (kat == 45) sciecie(45, ogon45_z); else sciecie();
        }
        kolek(ogon_kolek);
    }
}

// ---------- WZORNIK otworów modułu ----------
module wzornik() {
    difference() {
        cube([mod_dl, mod_sz, 1.2]);
        translate([kosz_ups + 3, 5, -1]) cube([mod_dl - kosz_ups - kosz_usb - 5, mod_sz - 10, 4]);
        for (x = [mod_otw_x, mod_dl - mod_otw_xu], y = [mod_otw_y, mod_sz - mod_otw_y])
            translate([x, y, -1]) cylinder(d = mod_otw_d, h = 4);
    }
}

// ---------- Makiety ----------
module modul() {
    color("green") difference() {
        kostka(mx0, mx1, my0, my1, z_md, z_mg);
        for (p = mod_otw) walec(p, mod_otw_d, z_md - 1, z_mg + 1);
    }
    h = mod_wys - mod_tyl;
    function mm(x, y) = [mx1 - x, my1 - y];   // x od USB-C, y od krawędzi 5V-
    color("silver") {
        for (p = [mm(22, 14), mm(22, 26), mm(62, 11), mm(54, 11)]) walec(p, 6.6, z_mg, z_mg + h);
        kostka(mx1 - 7, mx1 + usbc_wyst, myc + usbc_y - 4.5, myc + usbc_y + 4.5, z_mg, z_mg + usbc_wys);
    }
    color("gray") kostka(mx1 - 44, mx1 - 33, myc - 7, myc + 5, z_mg, z_mg + 5);
    color("red") kostka(mx1 - 16, mx1 - 13, my1 - 6, my1 - 3.5, z_mg, z_mg + 0.8);       // diody ładowania
    color("#222") difference() {
        kostka(mx0 + kosz_ups, mx1 - kosz_usb, myc - kosz_sz/2, myc + kosz_sz/2, z_ogn, z_md);
        kostka(mx0 + kosz_ups + 1.5, mx1 - kosz_usb - 1.5, myc - kosz_sz/2 + 1, myc + kosz_sz/2 - 1, z_ogn - 1, z_md - 1);
    }
    xs = (mx0 + kosz_ups + mx1 - kosz_usb)/2;
    color("DeepSkyBlue") for (s = [-1, 1])
        translate([xs - 32.5, myc + s*9.9, z_ogn + 9.25]) rotate([0, 90, 0]) cylinder(d = 18.5, h = 65);
}
module sruba(p, z_leb, kier) {   // kier +1: ostrze w stronę +Z
    color("silver") translate([p[0], p[1], z_leb]) mirror([0, 0, kier > 0 ? 0 : 1]) {
        cylinder(d = 2.9, h = sruba_l);
        translate([0, 0, -2.4]) cylinder(d = 5.8, h = 2.4);
    }
}
module sruby() {
    for (p = otwory) sruba(p, -4, 1);
    for (p = concat(wkr_gora, wkr_dol)) sruba(p, z_prz - wkr_podpora, 1);
    for (p = mod_otw) sruba(p, z_mg + 0.02, -1);
    sruba(kl_sr, z_tyl + 3.1, 1);
}
module popychacze() { for (i = [0, 1]) popychacz(i); }

// ---------- Widoki ----------
module calosc(d = 0) {
    translate([0, 0, 2*d]) color("SteelBlue") przod();
    translate([0, 0, d]) plytka();
    translate([0, 0, 0]) color("Orange") srodek();
    translate([0, 0, -d]) color("Crimson") popychacze();
    translate([0, 0, -d]) modul();
    translate([0, 0, -2*d]) color("LightSlateGray") komora();
    translate([0, 0, -3*d]) color("SeaGreen") klapka();
    translate([0, 0, -3*d]) color("DarkOrange") ogony(ogony);
    if (d == 0) sruby();
}

if (czesc == "zlozenie") rotate([90 - ustaw, 0, 0]) calosc();
else if (czesc == "rozstrzelone") calosc(32);
else if (czesc == "przekroj") difference() { calosc(); kostka(-100, 100, -3.85, 100, -100, 100); }
else if (czesc == "przod")  scale(skala) translate([0, 0, z_gora]) rotate([180, 0, 0]) przod();
else if (czesc == "srodek") scale(skala) translate([0, 0, -z_prz]) srodek();
else if (czesc == "komora") scale(skala) translate([0, 0, -z_tyl]) komora();
else if (czesc == "klapka") scale(skala) translate([0, 0, -z_tyl]) klapka();
else if (czesc == "popychacze") scale(skala) for (i = [0, 1])
    translate([i*6, 0, -pop_y[0]]) rotate([90, 0, 0]) popychacz(i);
else if (czesc == "ogony60") scale(skala)    // drukowane na powierzchni, która stoi na stole
    translate([0, 0, -((noga_y + (sciecie_z - z_tyl)*tan(kat_odch))*sin(30) + (z_tyl - 0.15)*cos(30))]) rotate([30, 0, 0]) ogony(60);
else if (czesc == "ogony30") scale(skala) translate([0, 0, -z_tyl + ogon_l]) ogony(30);
else if (czesc == "ogony45") scale(skala) translate([0, 0, -z_tyl + ogon45_l]) ogony(45);
else if (czesc == "wzornik") scale(skala) wzornik();
else if (czesc == "kolizja") {     // każdy test ma dać pusty wynik
    if (test == 0) intersection() { union() { przod(); srodek(); komora(); klapka(); popychacze(); } plytka(); }
    if (test == 1) intersection() { union() { przod(); srodek(); komora(); klapka(); popychacze(); } modul(); }
    if (test == 2) intersection() { srodek(); przod(); }
    if (test == 3) intersection() { srodek(); komora(); }
    if (test == 4) intersection() { komora(); klapka(); }
    if (test == 5) intersection() { union() { przod(); srodek(); komora(); klapka(); } popychacze(); }
    if (test == 6) intersection() { sruby(); union() { plytka(); modul(); popychacze(); } }
    if (test == 7) intersection() { popychacz(0); popychacz(1); }
    if (test == 8) intersection() { ogony(ogony); union() { komora(); sruby(); klapka(); } }
}
