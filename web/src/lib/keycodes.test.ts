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

describe("hidFromKeyboardCode", () => {
  it("traduce códigos físicos del navegador a HID", async () => {
    const { hidFromKeyboardCode, modFromKeyboardCode } = await import("./keycodes");
    expect(hidFromKeyboardCode("KeyC")).toBe(0x06);
    expect(hidFromKeyboardCode("Digit0")).toBe(0x27);
    expect(hidFromKeyboardCode("F13")).toBe(0x68);
    expect(hidFromKeyboardCode("Semicolon")).toBe(0x33);
    expect(hidFromKeyboardCode("ArrowUp")).toBe(0x52);
    expect(hidFromKeyboardCode("ControlLeft")).toBeNull();
    expect(modFromKeyboardCode("ControlLeft")).toBe(0x01);
    expect(modFromKeyboardCode("AltRight")).toBe(0x40);
    expect(modFromKeyboardCode("KeyA")).toBe(0);
  });
});
