// Iconos de 48x48 RGB565 big-endian, el formato que dibuja el firmware.

export const ICON_SIZE = 48;
/** Fondo de celda del firmware (RGB565 0x18E3); se usa para mezclar la transparencia. */
export const CELL_BG: [number, number, number] = [0x18, 0x1c, 0x18];

export function rgbaToRgb565BE(rgba: Uint8ClampedArray, bg: [number, number, number] = CELL_BG): Uint8Array {
  const out = new Uint8Array((rgba.length / 4) * 2);
  for (let i = 0, o = 0; i < rgba.length; i += 4, o += 2) {
    const a = rgba[i + 3] / 255;
    const r = Math.round(rgba[i] * a + bg[0] * (1 - a));
    const g = Math.round(rgba[i + 1] * a + bg[1] * (1 - a));
    const b = Math.round(rgba[i + 2] * a + bg[2] * (1 - a));
    const v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
    out[o] = v >> 8;
    out[o + 1] = v & 0xff;
  }
  return out;
}

/** Recorte cuadrado centrado para encuadrar una imagen de cualquier proporción. */
export function fitSquare(w: number, h: number) {
  const s = Math.min(w, h);
  return { sx: Math.floor((w - s) / 2), sy: Math.floor((h - s) / 2), s };
}

/** Dibuja una imagen (o SVG) en 48x48 sobre el fondo de celda y la convierte. Solo navegador. */
export async function imageToIcon(src: CanvasImageSource & { width: number; height: number }, pad = 0): Promise<{ rgb565: Uint8Array; dataUrl: string }> {
  const c = document.createElement("canvas");
  c.width = c.height = ICON_SIZE;
  const ctx = c.getContext("2d")!;
  const { sx, sy, s } = fitSquare(src.width, src.height);
  ctx.drawImage(src, sx, sy, s, s, pad, pad, ICON_SIZE - 2 * pad, ICON_SIZE - 2 * pad);
  const rgba = ctx.getImageData(0, 0, ICON_SIZE, ICON_SIZE).data;
  const rgb565 = rgbaToRgb565BE(rgba);
  // vista previa tal cual se verá en el deck
  ctx.globalCompositeOperation = "destination-over";
  ctx.fillStyle = `rgb(${CELL_BG.join(",")})`;
  ctx.fillRect(0, 0, ICON_SIZE, ICON_SIZE);
  return { rgb565, dataUrl: c.toDataURL() };
}
