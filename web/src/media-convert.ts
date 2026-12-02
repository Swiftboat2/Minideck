// Conversión de fotos y GIF en el navegador al tamaño exacto de un hueco de la pantalla.
import { applyPalette, GIFEncoder, quantize } from "gifenc";
import { coverRect, encodeImg, MAX_MEDIA_BYTES, planGifFit } from "./lib/media";

export interface Converted { bytes: Uint8Array; previewUrl: string; note?: string }

const MAX_SOURCE_FRAMES = 300;  // tope de cuadros leídos del original (memoria del navegador)

function hexToRgb(hex: string): [number, number, number] {
  const v = parseInt(hex.slice(1), 16);
  return [(v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff];
}

function drawCover(src: CanvasImageSource, sw: number, sh: number, w: number, h: number, bg: string) {
  const c = document.createElement("canvas");
  c.width = w; c.height = h;
  const ctx = c.getContext("2d", { willReadFrequently: true })!;
  ctx.fillStyle = bg;
  ctx.fillRect(0, 0, w, h);
  const r = coverRect(sw, sh, w, h);
  ctx.drawImage(src, r.sx, r.sy, r.sw, r.sh, 0, 0, w, h);
  return c;
}

/** Foto → `.img` (primer cuadro si es un GIF). */
export async function convertImage(file: File, w: number, h: number, bg: string): Promise<Converted> {
  const bmp = await createImageBitmap(file);
  const c = drawCover(bmp, bmp.width, bmp.height, w, h, bg);
  bmp.close();
  const rgba = c.getContext("2d")!.getImageData(0, 0, w, h).data;
  return { bytes: encodeImg(rgba, w, h, hexToRgb(bg)), previewUrl: c.toDataURL() };
}

interface Frame { rgba: Uint8ClampedArray; delay: number }

async function readFrames(file: File, w: number, h: number, bg: string): Promise<Frame[]> {
  if (!("ImageDecoder" in window)) throw new Error("Este navegador no puede leer GIF animados. Usá Chrome o Edge.");
  const Decoder = (window as unknown as { ImageDecoder: new (o: object) => ImageDecoderLike }).ImageDecoder;
  const dec = new Decoder({ data: await file.arrayBuffer(), type: file.type || "image/gif" });
  await dec.tracks.ready;
  const count = Math.min(dec.tracks.selectedTrack?.frameCount ?? 1, MAX_SOURCE_FRAMES);
  const frames: Frame[] = [];
  for (let i = 0; i < count; i++) {
    const { image } = await dec.decode({ frameIndex: i });
    const c = drawCover(image as unknown as CanvasImageSource, image.displayWidth, image.displayHeight, w, h, bg);
    frames.push({ rgba: c.getContext("2d")!.getImageData(0, 0, w, h).data, delay: Math.max(20, Math.round((image.duration ?? 100000) / 1000)) });
    image.close();
  }
  dec.close();
  return frames;
}

function encode(frames: Frame[], keep: number[], delays: number[], w: number, h: number) {
  const gif = GIFEncoder();
  keep.forEach((fi, i) => {
    const { rgba } = frames[fi];
    const palette = quantize(rgba, 256);
    gif.writeFrame(applyPalette(rgba, palette), w, h, { palette, delay: delays[i] });
  });
  gif.finish();
  return gif.bytes();
}

/** GIF → GIF re-codificado al tamaño del hueco, sin pasarse de 1 MB (baja fps y después recorta el final). */
export async function convertGif(file: File, w: number, h: number, bg: string): Promise<Converted> {
  const frames = await readFrames(file, w, h, bg);
  const delays = frames.map((f) => f.delay);
  let keep = frames.map((_, i) => i);
  let kept = delays;
  let bytes = encode(frames, keep, kept, w, h);
  let reason: "none" | "fps" | "fps+end" = "none";
  for (let tries = 0; bytes.length > MAX_MEDIA_BYTES && tries < 4; tries++) {
    const perFrame = (bytes.length / keep.length) * 1.08;  // margen: la estimación por cuadro no es exacta
    const plan = planGifFit(delays, perFrame, MAX_MEDIA_BYTES);
    keep = plan.keep; kept = plan.delays;
    if (plan.reason !== "none") reason = plan.reason;
    bytes = encode(frames, keep, kept, w, h);
  }
  if (bytes.length > MAX_MEDIA_BYTES) throw new Error("El GIF es demasiado pesado aun recortado. Probá con uno más corto.");
  const note =
    reason === "fps" ? `El GIF era muy pesado: se usan ${keep.length} de ${frames.length} cuadros (misma duración, menos fluido).` :
    reason === "fps+end" ? `El GIF era muy pesado: quedan ${keep.length} cuadros y se recortó el final.` : undefined;
  const previewUrl = URL.createObjectURL(new Blob([bytes as Uint8Array<ArrayBuffer>], { type: "image/gif" }));
  return { bytes, previewUrl, note };
}

// Tipos mínimos de WebCodecs ImageDecoder (no están en todas las versiones de lib.dom).
interface DecodedImage { displayWidth: number; displayHeight: number; duration: number | null; close(): void }
interface ImageDecoderLike {
  tracks: { ready: Promise<void>; selectedTrack: { frameCount: number } | null };
  decode(o: { frameIndex: number }): Promise<{ image: DecodedImage }>;
  close(): void;
}
