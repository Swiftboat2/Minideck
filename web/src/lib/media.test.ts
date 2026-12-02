import { describe, expect, it } from "vitest";
import { coverRect, encodeImg, MAX_MEDIA_BYTES, mediaName, planGifFit } from "./media";

describe("encodeImg", () => {
  it("cabecera w,h en little-endian y píxeles RGB565 big-endian", () => {
    const rgba = new Uint8ClampedArray([255, 0, 0, 255, 255, 255, 255, 255]);
    expect([...encodeImg(rgba, 2, 1, [0, 0, 0])]).toEqual([2, 0, 1, 0, 0xf8, 0x00, 0xff, 0xff]);
  });
});

describe("coverRect", () => {
  it("recorta los costados de una imagen ancha", () => expect(coverRect(200, 100, 100, 100)).toEqual({ sx: 50, sy: 0, sw: 100, sh: 100 }));
  it("recorta arriba y abajo de una imagen alta", () => expect(coverRect(100, 200, 100, 50)).toEqual({ sx: 0, sy: 75, sw: 100, sh: 50 }));
});

describe("planGifFit", () => {
  it("si entra no toca nada", () => {
    expect(planGifFit([100, 100], 300, 1000)).toEqual({ keep: [0, 1], delays: [100, 100], reason: "none" });
  });
  it("primero baja los cuadros por segundo y suma las pausas", () => {
    expect(planGifFit([100, 100, 100, 100], 300, 1000)).toEqual({ keep: [0, 2], delays: [200, 200], reason: "fps" });
  });
  it("si no alcanza, también recorta el final", () => {
    expect(planGifFit(Array(10).fill(50), 500, 1000)).toEqual({ keep: [0, 4], delays: [200, 200], reason: "fps+end" });
  });
  it("tope de 1 MB", () => expect(MAX_MEDIA_BYTES).toBe(1048576));
});

describe("mediaName", () => {
  it("arma un nombre válido para el firmware a partir del archivo", () => {
    expect(mediaName("Mi Gato (1).GIF", "gif")).toMatch(/^mi-gato-1-[a-z0-9]{4}\.gif$/);
    expect(mediaName("ñandú.png", "img")).toMatch(/^[a-z0-9_-]{1,32}\.img$/);
  });
});
