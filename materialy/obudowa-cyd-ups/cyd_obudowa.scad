// =====================================================================
//  Obudowa do ESP32-2432S028 "Cheap Yellow Display" (2,8")
//  2 części: PRZÓD (ramka ekranu) + TYŁ (wanienka), skręcane 4x M3x10
//
//  Układ współrzędnych (środek płytki = 0,0):
//    +X = strona USB,  -X = strona anteny ESP32
//    -Y = strona karty SD i złącz I2C/IO,  +Y = strona głośnika i przycisków
//    Z=0 tylna powierzchnia płytki, +Z w stronę ekranu
// =====================================================================

/* [Co pokazać] */
czesc = "zlozenie"; // [zlozenie, rozstrzelone, przod, tyl, druk, kolizja]

/* [Opcje] */
// "uniwersalne" = jedno szerokie okno (micro-USB, USB-C i złącze Serial); "micro" = osobne okna
usb_wersja   = "uniwersalne"; // [uniwersalne, micro]
zlacza_io    = true;   // okna na 2 złącza JST (I2C / IO) obok karty SD
zlacze_glosnik = true; // otwór w dnie nad pionowym złączem głośnika
otwor_ldr    = true;   // otwór na czujnik światła w ramce
otwor_led    = true;   // otwór na diodę RGB z tyłu
przyciski    = true;   // sprężyste języczki BOOT / RST z tyłu
wentylacja   = true;

/* [Wymiary obudowy] */
scianka   = 2.4;   // grubość ścianek bocznych
przod_gr  = 2.0;   // grubość ramki
tyl_gr    = 2.0;   // grubość dna
luz       = 0.5;   // luz wokół płytki (na stronę)
luz_lcd   = 0.3;   // luz między ekranem a ramką
luz_zamka = 0.15;  // luz na zakładce przód/tył
glebokosc = 5;     // miejsce za płytką (najwyższy element, przełączniki, ma 4,7 mm)
klawisz_z = -4.6;  // wysokość płaskiej powierzchni klawiszy (bliżej 0 = klika wcześniej)
skala = 1;          // skala wydruku (1 = wymiar nominalny)

/* [Okno ekranu] */
okno_x  = 60;
okno_y  = 46;
okno_dx = -2.5;    // pole widoczne jest przesunięte w stronę anteny

/* [Śruby M3] */
sruba_otwor = 3.4; // przelot
sruba_pilot = 2.6; // otwór w ramce, w który wkręca się śruba
sruba_leb   = 6.0; // średnica pogłębienia na łeb
sruba_dno   = 4.0; // materiał między łbem a płytką

/* [Hidden] */
$fn = 48;
e = 0.01;
pcb = [86, 50, 1.6];
otwory = [for (x = [-39, 39], y = [-21, 21]) [x, y]];
lcd_h = 3.5;

wx = pcb.x/2 + luz;                 // wnętrze
wy = pcb.y/2 + luz;
zx = wx + scianka;                  // zewnątrz
zy = wy + scianka;
z_podzial = pcb.z;                  // linia podziału
z_ramka   = pcb.z + lcd_h + luz_lcd;// wewnętrzna strona ramki
z_gora    = z_ramka + przod_gr;
z_dno     = -glebokosc;
z_spod    = z_dno - tyl_gr;
zakl_h    = 2.0;                    // wysokość zakładki
zakl_gr   = (scianka - luz_zamka)/2;
r_wew = 2;
r_zew = r_wew + scianka;

// ---------- pomocnicze ----------
module obrys(x, y, r) { offset(r) square([2*(x - r), 2*(y - r)], center = true); }
module blok(x, y, r, z0, z1) { translate([0, 0, z0]) linear_extrude(z1 - z0) obrys(x, y, r); }
module kostka(x0, x1, y0, y1, z0, z1) { translate([x0, y0, z0]) cube([x1 - x0, y1 - y0, z1 - z0]); }
module walec(p, d, z0, z1, d2 = undef) {
    translate([p.x, p.y, z0]) cylinder(d1 = d, d2 = is_undef(d2) ? d : d2, h = z1 - z0);
}

// Okna na złącza; z1 = górna krawędź (dla tyłu wycinane aż przez zakładkę).
module okna_usb(z1) {
    if (usb_wersja == "uniwersalne")
        kostka(wx - 1, zx + 1, -16, 15, -5.5, z1);
    else
        kostka(wx - 1, zx + 1, -15.5, -3, -5.5, z1);
}
module okna_boczne(z1) {
    if (usb_wersja == "micro") kostka(wx - 1, zx + 1, 3.5, 14.5, -4.5, z1); // Serial
    kostka(-3.8, 13.6, -zy - 1, -wy + 1, -2.8, z1);                         // karta SD
    if (zlacza_io) for (x = [-27.8, -11.8])
        kostka(x - 5.5, x + 5.5, -zy - 1, -wy + 1, -4.5, z1);
}

// ---------- PRZÓD ----------
module przod() {
    faza = 0.8;
    difference() {
        union() {
            difference() {
                union() {
                    blok(zx, zy, r_zew, z_podzial, z_gora - faza);
                    hull() {
                        blok(zx, zy, r_zew, z_gora - faza - e, z_gora - faza);
                        blok(zx - faza, zy - faza, r_zew - faza, z_gora - e, z_gora);
                    }
                }
                blok(wx, wy, r_wew, z_podzial - 1, z_ramka);
                // gniazdo zakładki
                blok(wx + zakl_gr + luz_zamka, wy + zakl_gr + luz_zamka,
                     r_wew + zakl_gr + luz_zamka, z_podzial - 1, z_podzial + zakl_h + 0.2);
            }
            if (otwor_ldr) difference() {   // osłona czujnika przed światłem ekranu
                kostka(-43.2, -35.8, -18.9, -9.1, pcb.z + 0.2, z_ramka + e);
                kostka(-42, -37, -17.7, -10.3, pcb.z - 1, z_ramka + 1);
            }
            for (p = otwory) walec(p, 7, pcb.z, z_ramka + e);   // słupki
        }
        // okno ekranu ze skosem
        hull() {
            translate([okno_dx, 0, z_ramka - 1]) linear_extrude(1.6) square([okno_x, okno_y], center = true);
            translate([okno_dx, 0, z_gora]) linear_extrude(e)
                square([okno_x + 2*(przod_gr - 0.6), okno_y + 2*(przod_gr - 0.6)], center = true);
        }
        for (p = otwory) {
            walec(p, sruba_pilot, pcb.z - 1, z_gora - 0.8);
            walec(p, sruba_pilot + 0.8, pcb.z - e, pcb.z + 0.4, sruba_pilot); // wprowadzenie
        }
        if (otwor_ldr) {
            walec([-39.5, -14], 3, z_ramka - 1, z_gora + 1);
            walec([-39.5, -14], 3, z_gora - 1, z_gora + e, 5);
        }
    }
}

// ---------- TYŁ ----------
// Klawisze sprężyste, rysowane w rzucie na płytkę. RESET biegnie wzdłuż Y,
// BOOT prostopadle do niego (w stronę USB). Switche na płytce są co 4 mm.
klaw_s  = 0.8;    // szczelina wokół klawiszy
klaw_gr = 1.2;    // grubość sprężynującej części
reset_y0 = 7;     // nasada RESET
boot_x1  = -14;   // nasada BOOT

module pr(x0, x1, y0, y1) { translate([x0, y0]) square([x1 - x0, y1 - y0]); }
module klawisze() {
    pr(-35.6, -30, reset_y0, 16.8);          // RESET, część szeroka
    pr(-34.3, -32.05, reset_y0, 23.2);       // RESET, końcówka przy switchu
    pr(-31.25, boot_x1, 17.6, 23.2);         // BOOT
}
module szczeliny() {
    s = klaw_s;
    pr(-35.6 - s, -35.6, reset_y0, 16.8 + s);
    pr(-35.6 - s, -34.3, 16.8, 16.8 + s);
    pr(-34.3 - s, -34.3, 16.8, 23.2 + s);
    pr(-34.3 - s, boot_x1, 23.2, 23.2 + s);
    pr(-32.05, -31.25, 16.8, 23.2 + s);
    pr(-32.05, boot_x1, 17.6 - s, 17.6);
    pr(-30, -30 + s, reset_y0, 17.6);
}
module napis(x, y, obrot, t) {   // czytany od tyłu
    translate([x, y, z_spod + 0.3]) rotate([180, 0, 0]) rotate(obrot)
        linear_extrude(1) text(t, size = 2.8, halign = "center", valign = "center",
                               font = "Liberation Sans:style=Bold");
}

// Osłona diody RGB
led = [-12.5, -14];
led_otwor = 6;
module oslona_led() {
    translate([led.x, led.y, z_dno - e]) linear_extrude(-0.8 - z_dno) difference() {
        square(8.8, center = true);
        square(6.4, center = true);
    }
}

module tyl() {
    faza = 0.8;
    difference() {
        union() {
            difference() {
                union() {
                    hull() {
                        blok(zx - faza, zy - faza, r_zew - faza, z_spod, z_spod + e);
                        blok(zx, zy, r_zew, z_spod + faza, z_spod + faza + e);
                    }
                    blok(zx, zy, r_zew, z_spod + faza, z_podzial);
                    blok(wx + zakl_gr, wy + zakl_gr, r_wew + zakl_gr, z_podzial - e, z_podzial + zakl_h);
                }
                blok(wx, wy, r_wew, z_dno, z_podzial + zakl_h + 1);
            }
            for (p = otwory) przelotka(p);
            if (otwor_led) oslona_led();
        }
        for (p = otwory) otwor_sruby(p);
        okna_usb(z_podzial + zakl_h + 1);
        okna_boczne(z_podzial + zakl_h + 1);
        if (otwor_led) {
            walec(led, led_otwor, z_spod - 1, z_dno + e);
            walec(led, led_otwor + 2, z_spod - e, z_spod + 1, led_otwor);   // skos
        }
        if (zlacze_glosnik) {
            kostka(9.2, 18.2, 18.5, 25.2, z_spod - 1, z_dno + 1);
            hull() {   // skos ułatwiający włożenie wtyczki
                kostka(9.2, 18.2, 18.5, 25.2, z_spod + 1.2, z_spod + 1.2 + e);
                kostka(8, 19.4, 17.3, 25.2, z_spod - e, z_spod);
            }
        }
        if (wentylacja) for (x = [-4 : 4 : 28])
            hull() for (y = [-9, 9]) walec([x, y], 1.8, z_spod - 1, z_dno + 1);
        if (wentylacja) for (x = [-36 : 4 : -16])
            hull() for (y = [-8, 4]) walec([x, y], 1.8, z_spod - 1, z_dno + 1);
        if (przyciski) {
            translate([0, 0, z_spod - 1]) linear_extrude(tyl_gr + 1 + e) szczeliny();
            translate([0, 0, z_spod + klaw_gr]) linear_extrude(tyl_gr - klaw_gr + e) klawisze();
            napis(-22, 20.3, 0, "BOOT");
            napis(-32.8, 12, 90, "RST");
        }
    }
    if (przyciski) {   // płaskie powierzchnie naciskające switche
        kostka(-34.3, -32.05, 14.5, 23.2, z_spod + klaw_gr - e, klawisz_z);
        kostka(-31.25, -27.6, 17.6, 23.2, z_spod + klaw_gr - e, klawisz_z);
    }
}

// Przelotka śruby: pełny słupek zrośnięty z narożnikiem obudowy.
// Nad gniazdem łba zostaje ok. 2,8 mm litego materiału na pełnej średnicy.
module przelotka(p) {
    d = sruba_leb + 3.2;
    difference() {
        union() {
            hull() {
                walec(p, d, z_dno - e, -1.2);
                translate([p.x > 0 ? p.x : -wx - 0.4, p.y > 0 ? p.y : -wy - 0.4, z_dno - e])
                    cube([wx + 0.4 - abs(p.x), wy + 0.4 - abs(p.y), -1.2 - z_dno + e]);
            }
            walec(p, d, -1.2 - e, 0, 6.6);
        }
        if (p.x < 0 && p.y > 0) {   // miejsce na języczek i przycisk RESET
            kostka(-35.1, -30, 10, 27, z_dno, 1);
            kostka(-35.8, -30, 16, 27, -4.2, 1);
        }
    }
}

// Pogłębienie na łeb drukowane dnem w dół, bez podpór (mostki schodkowe).
module otwor_sruby(p) {
    walec(p, sruba_otwor, z_spod - 1, 1);
    walec(p, sruba_leb, z_spod - 1, -sruba_dno);
    translate([p.x, p.y, -sruba_dno - e]) {
        linear_extrude(0.2 + e) intersection() {
            circle(d = sruba_leb);
            square([sruba_otwor, sruba_leb], center = true);
        }
        linear_extrude(0.4 + e) square(sruba_otwor, center = true);
    }
}

// ---------- Makieta płytki (tylko podgląd / test kolizji) ----------
module plytka() {
    color("gold") difference() {
        blok(43, 25, 2.5, 0, pcb.z);
        for (p = otwory) walec(p, 3.2, -1, 3);
    }
    color("dimgray") kostka(-34.5, 34.5, -25, 25, pcb.z, pcb.z + lcd_h);
    color("black")   kostka(-32, 27, -22.5, 22.5, pcb.z + lcd_h, pcb.z + lcd_h + 0.05);
    color("white")   kostka(-41, -38, -17, -11, pcb.z, pcb.z + 0.5);    // LDR
    color("silver") {
        kostka(-43, -17.6, -9, 9, -3, 0);                // ESP32
        kostka(38.1, 43.6, -13.2, -5.4, -2.5, 0);        // micro-USB
        kostka(-2.6, 12.4, -24.9, -9.9, -1.8, 0);        // SD
    }
    color("ivory") {
        kostka(37.5, 42, 4, 14, -3.5, 0);                // Serial
        kostka(-32.8, -22.8, -24.9, -20.6, -3.5, 0);     // IO
        kostka(-16.8, -6.8, -24.9, -20.6, -3.5, 0);      // I2C
        kostka(11.4, 19, 20.6, 23.8, -4.6, 0);           // głośnik
        kostka(-15, -10, -16.5, -11.5, -1.5, 0);         // LED RGB
    }
    for (x = [-29.65, -33.65]) {
        color("gray")  kostka(x - 1.75, x + 1.75, 17.2, 23.2, -3.7, 0);
        color("white") kostka(x - 0.75, x + 0.75, 18.7, 21.7, -4.7, -3.7);
    }
}

// ---------- Widoki ----------
module przod_druk() { scale(skala) translate([0, 0, z_gora]) rotate([180, 0, 0]) przod(); }
module tyl_druk()   { scale(skala) translate([0, 0, -z_spod]) tyl(); }

if (czesc == "zlozenie") {
    color("SteelBlue") przod();
    color("LightSlateGray") tyl();
    plytka();
} else if (czesc == "rozstrzelone") {
    translate([0, 0, 25]) color("SteelBlue") przod();
    translate([0, 0, -25]) color("LightSlateGray") tyl();
    plytka();
} else if (czesc == "przod") przod_druk();
else if (czesc == "tyl") tyl_druk();
else if (czesc == "druk") {
    translate([0, -zy - 4, 0]) przod_druk();
    translate([0,  zy + 4, 0]) tyl_druk();
} else if (czesc == "kolizja") {
    // Wynik powinien być pusty
    intersection() { union() { przod(); tyl(); } plytka(); }
    intersection() { przod(); tyl(); }
}
