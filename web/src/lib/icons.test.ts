import { describe, expect, it } from "vitest";
import { CELL_BG, fitSquare, rgbaToRgb565BE } from "./icons";

describe("rgbaToRgb565BE", () => {
  it("blanco opaco = 0xFFFF", () => {
    expect(Array.from(rgbaToRgb565BE(new Uint8ClampedArray([255, 255, 255, 255])))).toEqual([0xff, 0xff]);
  });
  it("rojo puro = 0xF800 en big-endian", () => {
    expect(Array.from(rgbaToRgb565BE(new Uint8ClampedArray([255, 0, 0, 255])))).toEqual([0xf8, 0x00]);
  });
  it("transparente toma el fondo de celda 0x18E3", () => {
    expect(Array.from(rgbaToRgb565BE(new Uint8ClampedArray([255, 255, 255, 0])))).toEqual([0x18, 0xe3]);
  });
  it("CELL_BG corresponde a 0x18E3", () => {
    const [r, g, b] = CELL_BG;
    const v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
    expect(v).toBe(0x18e3);
  });
});

describe("fitSquare", () => {
  it("recorta al centro una imagen apaisada", () => expect(fitSquare(100, 50)).toEqual({ sx: 25, sy: 0, s: 50 }));
  it("recorta al centro una imagen vertical", () => expect(fitSquare(40, 80)).toEqual({ sx: 0, sy: 20, s: 40 }));
});
