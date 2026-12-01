// Minideck - parámetros compartidos
// Ejes: X hacia la derecha, Y hacia atrás, Z hacia arriba. z = 0 es la cara superior de la carcasa.
// Distribución elegida: opción 4 invertida (pantalla horizontal arriba a la izquierda, perilla arriba a la
// derecha, USB-C por la pared izquierda, teclas 3x3 abajo). Así el botón BOOT mira a la pared trasera.

// ---------- medidos con test_fit_coupon (2026-12-01) ----------
sw_cut     = 14.1;   // calado de switch que traba firme
enc_hole   = 7.3;    // agujero del buje M7 del EC11
enc_tab_w  = 1.6;    // ranura antigiro
enc_tab_r  = [4.6, 8.6];

// ---------- verificados con test_top_zone (2026-12-01): encastre OK ----------
lcd_t        = 2.2;   // espesor del módulo LCD sobre el PCB (cara del LCD -> cara del PCB)
standoff_h   = 2.5;   // altura de los separadores dorados M2 en la cara trasera del PCB
lcd_cx_off   = 17.0;  // centro del área visible medido desde el borde corto opuesto al USB
lcd_win      = [32.4, 17.4];  // área visible del LCD (horizontal)

// ---------- placa Waveshare ESP32-S3-LCD-1.47B (plano del fabricante) ----------
board_l        = 36.37;
board_w        = 20.32;
pcb_t          = 1.6;
usb_protrude   = 1.6;   // cuánto sobresale el USB-C del borde del PCB
// separadores M2 en coordenadas de placa (x desde el borde opuesto al USB, y desde un borde largo)
standoffs_left  = [[1.97, 3.52], [1.97, 20.32 - 3.52]];
standoffs_right = [[36.37 - 2.40, 2.00], [36.37 - 2.40, 20.32 - 2.00]];
boot_from_usb_end = 6.5; // botones BOOT/RST (laterales) medidos desde el borde del USB

// ---------- carcasa ----------
pitch    = 19.05;
wall     = 2.5;
T        = 3.0;     // espesor de la tapa superior
plate_t  = 1.5;     // espesor bajo los switches (traba MX)
Hc       = 20;      // altura de la carcasa superior (cara superior -> borde inferior)
corner_r = 4;
tilt     = 8;       // inclinación en grados (la da la tapa inferior)
W        = 70;

grid_x0  = (W - 3 * pitch) / 2;
grid_y0  = wall + 3;
function key_c(i, j) = [grid_x0 + pitch * (i + 0.5), grid_y0 + pitch * (j + 0.5)];

board_xu = wall + usb_protrude;       // borde del PCB del lado del USB (izquierda)
board_xn = board_xu + board_l;        // borde opuesto al USB (derecha)
board_y0 = grid_y0 + 3 * pitch + 3;
board_y1 = board_y0 + board_w;
board_cy = (board_y0 + board_y1) / 2;
D        = board_y1 + 1.5 + wall;

// placa girada 180° respecto del plano del fabricante: coordenadas de placa -> mundo
function board_pt(b) = [board_xn - b[0], board_y1 - b[1]];
lcd_cx   = board_xn - lcd_cx_off;

enc_c    = [55, board_cy];

// alturas (z) de la pila pantalla/placa
z_pcb_front = -T - lcd_t;
z_pcb_back  = z_pcb_front - pcb_t;
z_clamp_top = z_pcb_back - standoff_h;
clamp_t     = 2.5;
usb_z       = z_pcb_back - 1.6;          // centro del receptáculo USB-C
usb_open    = [12.5, 7.5];               // abertura para el conector del cable (ancho, alto)
boot_z      = z_pcb_back - 0.9;
boot_x      = board_xu + boot_from_usb_end;   // BOOT mira a la pared trasera

// tornillos M3 tapa inferior -> carcasa (autorroscantes en el plástico)
case_screws = [[5.0, 5.0], [W - 5.0, 5.0], [W - 4.8, grid_y0 + 3 * pitch + 0.5], [4.8, grid_y0 + 3 * pitch + 0.5], [W - 5.0, D - 4.5]];
clamp_screw = [board_xn + 4, board_cy];
m3_pilot = 2.5;  m3_clear = 3.4;  m3_head = 6.5;
m2_clear = 2.4;

// perfboard (recortada) sobre postes de la tapa inferior
pb_posts = [[12.5, 12.5], [57.5, 12.5], [12.5, 52.5], [57.5, 52.5]];
pb_post_h = 5;
