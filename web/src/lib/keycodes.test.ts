import { describe, expect, it } from "vitest";
import { describeAction, KEYS, CONSUMER } from "./keycodes";

describe("keycodes", () => {
  it("tiene letras, números y F1..F24", () => {
    expect(KEYS.find((k) => k.code === 0x04)?.label).toBe("A");
    expect(KEYS.find((k) => k.code === 0x27)?.label).toBe("0");
    expect(KEYS.find((k) => k.code === 0x73)?.label).toBe("F24");
  });
  it("tiene los controles multimedia básicos", () => {
    expect(CONSUMER.map((c) => c.usage)).toEqual(expect.arrayContaining([0xcd, 0xb5, 0xb6, 0xe2, 0xe9, 0xea]));
  });
  it("describe combinaciones", () => {
    expect(describeAction({ type: "keys", mods: 0x01 | 0x02, codes: [0x29] })).toBe("Ctrl + Shift + Esc");
    expect(describeAction({ type: "media", usage: 0xcd })).toBe("Play / Pausa");
    expect(describeAction({ type: "profile", op: "next", index: 0 })).toBe("Perfil siguiente");
    expect(describeAction({ type: "none" })).toBe("Sin acción");
  });
});
