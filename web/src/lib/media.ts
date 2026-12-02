// Fotos y GIF para la pantalla: se preparan en el navegador al tamaño exacto del hueco.
import { rgbaToRgb565BE } from "./icons";

export const MAX_MEDIA_BYTES = 1048576;

/** `.img` del firmware: [w u16 LE][h u16 LE] + RGB565 big-endian. La transparencia se mezcla con `bg`. */
export function encodeImg(rgba: Uint8ClampedArray, w: number, h: number, bg: [number, number, number]): Uint8Array {
  const px = rgbaToRgb565BE(rgba, bg);
  const out = new Uint8Array(4 + px.length);
  out.set([w & 0xff, w >> 8, h & 0xff, h >> 8]);
  out.set(px, 4);
  return out;
}

/** Recorte de la imagen de origen para "cubrir" el hueco sin deformarla (como object-fit: cover). */
export function coverRect(srcW: number, srcH: number, dstW: number, dstH: number) {
  const scale = Math.max(dstW / srcW, dstH / srcH);
  const sw = Math.round(dstW / scale), sh = Math.round(dstH / scale);
  return { sx: Math.round((srcW - sw) / 2), sy: Math.round((srcH - sh) / 2), sw, sh };
}

/**
 * Qué cuadros de un GIF conservar para no pasar de `max` bytes, estimando `frameBytes` por cuadro.
 * Primero saltea cuadros (hasta 1 de cada 4) sumando sus pausas; si no alcanza, recorta el final.
 */
export function planGifFit(delays: number[], frameBytes: number, max: number) {
  const n = delays.length;
  let step = 1;
  while (step < 4 && Math.ceil(n / step) * frameBytes > max) step++;
  let keep: number[] = [];
  let kept: number[] = [];
  for (let i = 0; i < n; i += step) {
    keep.push(i);
    kept.push(delays.slice(i, i + step).reduce((a, b) => a + b, 0));
  }
  let reason: "none" | "fps" | "fps+end" = step > 1 ? "fps" : "none";
  const maxFrames = Math.max(1, Math.floor(max / frameBytes));
  if (keep.length > maxFrames) {
    keep = keep.slice(0, maxFrames);
    kept = kept.slice(0, maxFrames);
    reason = "fps+end";
  }
  return { keep, delays: kept, reason };
}

/** Nombre de archivo válido para el firmware ([a-z0-9_-]{1,32} + extensión), único por subida. */
export function mediaName(fileName: string, ext: "img" | "gif") {
  const base = fileName.replace(/\.[^.]*$/, "").normalize("NFD").replace(/[\u0300-\u036f]/g, "")
    .toLowerCase().replace(/[^a-z0-9]+/g, "-").replace(/^-+|-+$/g, "").slice(0, 27) || "archivo";
  const id = Math.random().toString(36).slice(2, 6).padEnd(4, "0");
  return `${base}-${id}.${ext}`;
}

