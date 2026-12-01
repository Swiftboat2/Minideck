// Minideck - carcasa completa (paramétrica)
// Generar cada pieza con:  openscad -D 'part="top"' -o top_case.stl minideck.scad
// part = "top" | "lid" | "clamp" | "keycaps" | "test_top" | "assembly"

include <params.scad>

part = "assembly";
$fn = 48;
eps = 0.01;

// ---------------- utilidades ----------------
module rounded_rect(size, r) {
    offset(r) offset(-r) square(size);
}

module case_outline() { rounded_rect([W, D], corner_r); }

// ---------------- carcasa superior ----------------
module top_case() {
    top_shell();
    // bosses de tornillos de la tapa (después del bolsillo: llegan hasta la placa fina)
    for (p = case_screws)
        translate([p[0], p[1], -Hc]) difference() {
            cylinder(d = (p == case_screws[2] || p == case_screws[3] ? 5.5 : 6), h = Hc - plate_t - 0.2);
            translate([0, 0, -1]) cylinder(d = m3_pilot, h = 11);
        }
}

module top_shell() {
    difference() {
        union() {
            // cáscara
            difference() {
                translate([0, 0, -Hc]) linear_extrude(Hc) case_outline();
                translate([0, 0, -Hc - eps]) linear_extrude(Hc - T + eps)
                    offset(-wall) case_outline();
            }
            // boss del clamp de la placa
            translate([clamp_screw[0], clamp_screw[1], z_clamp_top]) cylinder(d = 6, h = -z_clamp_top - T + eps);
            // costillas que ubican la placa (no bajan del PCB)
            board_ribs();
        }
        // bolsillo bajo los switches: deja plate_t
        translate([grid_x0 - 0.5, grid_y0 - 0.5, -T - eps])
            cube([3 * pitch + 1, 3 * pitch + 1, T - plate_t + eps]);
        // calados de switches
        for (i = [0:2], j = [0:2])
            translate([key_c(i, j)[0], key_c(i, j)[1], -T - 1])
                linear_extrude(T + 2) square(sw_cut, center = true);
        // encoder
        translate([enc_c[0], enc_c[1], -T - 1]) {
            cylinder(d = enc_hole, h = T + 2);
            translate([-enc_tab_w / 2, enc_tab_r[0], 0]) cube([enc_tab_w, enc_tab_r[1] - enc_tab_r[0], T + 2]);
        }
        // ventana del LCD con chaflán hacia arriba
        lcd_window();
        // USB-C por la pared izquierda
        translate([-1, board_cy - usb_open[0] / 2, usb_z - usb_open[1] / 2])
            cube([wall + 2, usb_open[0], usb_open[1]]);
        // agujero para el botón BOOT (pared trasera): se aprieta con un clip
        translate([boot_x, D - wall - 2, boot_z]) rotate([-90, 0, 0]) cylinder(d = 1.6, h = wall + 3, $fn = 24);
        // agujero piloto M3 del clamp
        translate([clamp_screw[0], clamp_screw[1], z_clamp_top - eps]) cylinder(d = m3_pilot, h = 8);
    }
}

module lcd_window() {
    cx = lcd_cx;
    hull() {
        translate([cx, board_cy, -T - eps]) linear_extrude(eps) square(lcd_win, center = true);
        translate([cx, board_cy, 0]) linear_extrude(eps + 0.01) square(lcd_win + [2 * T * 0.6, 2 * T * 0.6], center = true);
    }
    // cuerpo del LCD por debajo de la tapa (nada debe tocarlo)
}

module board_ribs() {
    c = 0.3;  rib = 1.2;
    z0 = z_pcb_back;  h = -T - z_pcb_back + eps;
    // bordes largos delantero y trasero, y el borde corto opuesto al USB; el del USB lo cierra la pared
    x0 = board_xu - 1;  x1 = board_xn + c + rib;
    translate([x0, board_y0 - c - rib, z0]) cube([x1 - x0, rib, h]);
    translate([x0, board_y1 + c, z0]) cube([x1 - x0, rib, h]);
    translate([board_xn + c, board_y0 - c - rib, z0]) cube([rib, board_w + 2 * c + 2 * rib, h]);
}

// ---------------- clamp de la placa ----------------
// Se atornilla a los dos separadores M2 del lado opuesto al USB y a un boss M3 de la carcasa.
module board_clamp_2d() {
    hull() {
        for (s = standoffs_left) translate(board_pt(s)) circle(r = 2.2);
        translate(clamp_screw) circle(d = 7);
    }
}
module board_clamp() {
    difference() {
        translate([0, 0, z_clamp_top - clamp_t]) linear_extrude(clamp_t) board_clamp_2d();
        for (s = standoffs_left)
            translate([board_pt(s)[0], board_pt(s)[1], z_clamp_top - clamp_t - 1]) cylinder(d = m2_clear, h = clamp_t + 2);
        translate([clamp_screw[0], clamp_screw[1], z_clamp_top - clamp_t - 1]) cylinder(d = m3_clear, h = clamp_t + 2);
    }
}

// ---------------- tapa inferior (cuña inclinada) ----------------
lid_tf = 3;
lid_tb = lid_tf + D * tan(tilt);
module lid_wedge_solid() {
    // perfil en YZ extruido a lo largo de X, recortado con el contorno redondeado
    intersection() {
        rotate([90, 0, 90]) linear_extrude(W)
            polygon([[0, 0], [D, 0], [D, -lid_tb], [0, -lid_tf]]);
        translate([0, 0, -lid_tb - 1]) linear_extrude(lid_tb + 2) case_outline();
    }
}
module lid() {
    translate([0, 0, -Hc]) difference() {
        union() {
            lid_wedge_solid();
            for (p = pb_posts) translate([p[0], p[1], 0]) cylinder(d = 5.5, h = pb_post_h);
        }
        for (p = case_screws) {
            translate([p[0], p[1], -lid_tb - 1]) cylinder(d = m3_clear, h = lid_tb + 2);
            // contrapunzonado desde abajo: deja 3 mm de material
            translate([p[0], p[1], -lid_tb - 1]) cylinder(d = m3_head, h = lid_tb + 1 - 3);
        }
        for (p = pb_posts) translate([p[0], p[1], 0]) cylinder(d = m3_pilot, h = pb_post_h + 1);
    }
}

// ---------------- keycaps ----------------
cap_b = 18;  cap_t = 14;  cap_h = 7.5;  cap_wall = 1.4;  cap_top = 1.6;
stem_d = 5.6;  cross_l = 4.15;  cross_w = 1.3;  stem_depth = 4.0;
// iconos del perfil General (fuente Segoe MDL2 Assets de Windows)
icons = ["", "", "",   // copiar, pegar, deshacer      (fila de atrás)
         "", "", "",   // captura, escritorio, carpeta
         "", "", ""];  // admin. tareas, bloquear, perfil siguiente
icon_font = "Segoe MDL2 Assets";
icon_depth = 0.6;

module keycap(icon) {
    difference() {
        hull() {
            linear_extrude(0.01) rounded_rect_c(cap_b, 1.5);
            translate([0, 0, cap_h - 0.01]) linear_extrude(0.01) rounded_rect_c(cap_t, 1.5);
        }
        // hueco interior
        hull() {
            translate([0, 0, -eps]) linear_extrude(0.01) rounded_rect_c(cap_b - 2 * cap_wall, 0.8);
            translate([0, 0, cap_h - cap_top]) linear_extrude(0.01) rounded_rect_c(cap_t - 2 * cap_wall, 0.8);
        }
        // icono grabado en la cara superior
        translate([0, 0, cap_h - icon_depth]) linear_extrude(icon_depth + 0.1)
            text(icon, size = 8, font = icon_font, halign = "center", valign = "center");
    }
    // vástago MX
    difference() {
        translate([0, 0, 0.6]) cylinder(d = stem_d, h = cap_h - cap_top - 0.6 + eps);
        translate([0, 0, 0.6 - eps]) {
            translate([-cross_l / 2, -cross_w / 2, 0]) cube([cross_l, cross_w, stem_depth]);
            translate([-cross_w / 2, -cross_l / 2, 0]) cube([cross_w, cross_l, stem_depth]);
        }
    }
}
module rounded_rect_c(s, r) { offset(r) square(s - 2 * r, center = true); }

module keycaps_plate() {
    // impresas boca abajo (cara superior sobre la cama), sin soportes
    for (k = [0:8])
        translate([(k % 3) * 22, floor(k / 3) * 22, cap_h]) mirror([0, 0, 1]) keycap(icons[k]);
}

// ---------------- pieza de prueba de la zona superior ----------------
module test_top() {
    intersection() {
        top_case();
        translate([-1, board_y0 - 6, -14]) cube([W + 2, D, 15]);
    }
}

// ---------------- vista de conjunto ----------------
module assembly() {
    color("SlateGray") top_case();
    color("DimGray") lid();
    color("Goldenrod") board_clamp();
    color("SeaGreen") translate([board_xu, board_y0, z_pcb_back]) cube([board_l, board_w, pcb_t]);
    color("Black") translate([lcd_cx - lcd_win[0] / 2, board_cy - lcd_win[1] / 2, z_pcb_front]) cube([lcd_win[0], lcd_win[1], lcd_t]);
    for (i = [0:2], j = [0:2])
        color("Gainsboro") translate([key_c(i, j)[0], key_c(i, j)[1], 6.6]) keycap(icons[(2 - j) * 3 + i]);
    color("Silver") translate([enc_c[0], enc_c[1], 0]) cylinder(d = 6, h = 15);
}

// orientaciones de impresión
if (part == "top")      rotate([180, 0, 0]) top_case();                       // cara superior sobre la cama
if (part == "lid")      translate([0, 0, lid_tf * cos(tilt)])
                            rotate([tilt, 0, 0]) translate([0, 0, Hc]) lid(); // cara inclinada sobre la cama
if (part == "clamp")    board_clamp();
if (part == "keycaps")  keycaps_plate();
if (part == "test_top") rotate([180, 0, 0]) test_top();               // cara superior sobre la cama; el clamp es board_clamp.stl
if (part == "assembly") assembly();
