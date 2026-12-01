// Minideck - pieza de prueba de calados
// Imprimir con la cara superior (la de las etiquetas) apoyada en la cama, marco hacia arriba.
// 0.2 mm de capa, sin soportes. Las etiquetas quedan grabadas en la cara apoyada.
// Prueba: 3 calados de switch MX, 2 agujeros de encoder EC11, ventana de LCD 1.47".

$fn = 64;

// ---------- parámetros ----------
plate_t      = 1.5;    // espesor donde encastran las trabas del switch
rib_h        = 4.0;    // altura del marco de rigidez (hacia abajo)
rib_w        = 2.0;
pitch        = 19.05;  // separación estándar entre teclas
sw_sizes     = [13.9, 14.0, 14.1];
enc_holes    = [7.0, 7.3];        // buje roscado M7 del EC11
enc_tab_w    = 1.6;               // ranura para la pestaña antigiro
enc_tab_r    = [4.6, 8.6];        // desde/hasta (radio) de la ranura
lcd_win      = [17.4, 32.4];      // área activa típica de un LCD 1.47" 172x320
label_depth  = 0.4;
margin       = 6;

sw_zone_w  = pitch * len(sw_sizes);
enc_zone_w = 22;
lcd_zone_w = lcd_win[0] + 2 * margin;
W = sw_zone_w + enc_zone_w + lcd_zone_w;
H = max(pitch + 10, lcd_win[1] + 2 * margin);

module label(t, size = 3) {
    linear_extrude(label_depth + 0.01)
        text(t, size = size, halign = "center", valign = "center", font = "Liberation Sans:style=Bold");
}

module plate_2d() {
    difference() {
        square([W, H]);
        // switches
        for (i = [0 : len(sw_sizes) - 1]) {
            s = sw_sizes[i];
            translate([pitch * (i + 0.5), H / 2]) square([s, s], center = true);
        }
        // encoders
        for (i = [0 : len(enc_holes) - 1]) {
            translate([sw_zone_w + enc_zone_w / 2, H / 2 + (i == 0 ? 7 : -7)]) {
                circle(d = enc_holes[i]);
                translate([enc_tab_r[0], -enc_tab_w / 2])
                    square([enc_tab_r[1] - enc_tab_r[0], enc_tab_w]);
            }
        }
        // ventana LCD
        translate([sw_zone_w + enc_zone_w + lcd_zone_w / 2, H / 2])
            square(lcd_win, center = true);
    }
}

module rib_2d() {
    difference() {
        square([W, H]);
        translate([rib_w, rib_w]) square([W - 2 * rib_w, H - 2 * rib_w]);
    }
    // separadores entre zonas (no tocan los calados)
    for (x = [sw_zone_w, sw_zone_w + enc_zone_w])
        translate([x - rib_w / 2, 0]) square([rib_w, H]);
}

difference() {
    union() {
        // placa: la cara superior queda en z = 0
        translate([0, 0, -plate_t]) linear_extrude(plate_t) plate_2d();
        // marco hacia abajo
        translate([0, 0, -rib_h]) linear_extrude(rib_h - plate_t) rib_2d();
    }
    // etiquetas grabadas en la cara superior
    for (i = [0 : len(sw_sizes) - 1])
        translate([pitch * (i + 0.5), H - 3.2, -label_depth]) label(str(sw_sizes[i]), 2.4);
    for (i = [0 : len(enc_holes) - 1])
        translate([sw_zone_w + enc_zone_w / 2 - 8, H / 2 + (i == 0 ? 7 : -7), -label_depth])
            label(str(enc_holes[i]), 2.2);
}
