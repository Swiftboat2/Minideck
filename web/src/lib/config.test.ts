import { describe, expect, it } from "vitest";
import { defaultConfig, parseImported, validateConfig, type DeckConfig } from "./config";

const clone = (c: DeckConfig): DeckConfig => JSON.parse(JSON.stringify(c));

describe("defaultConfig", () => {
  it("es válida y tiene los 3 perfiles de fábrica", () => {
    const c = defaultConfig();
    expect(validateConfig(c)).toEqual([]);
    expect(c.profiles.map((p) => p.name)).toEqual(["General", "Multimedia", "Libre"]);
    expect(c.profiles[0].keys[0].action).toEqual({ type: "keys", mods: 1, codes: [6] });
    expect(c.profiles[0].encoder.long_press).toEqual({ type: "profile_menu" });
  });
});

describe("validateConfig rechaza", () => {
  const cases: [string, (c: DeckConfig) => void][] = [
    ["0 perfiles", (c) => { c.profiles = []; }],
    ["9 perfiles", (c) => { while (c.profiles.length < 9) c.profiles.push(clone(c).profiles[2]); }],
    ["8 teclas", (c) => { c.profiles[0].keys.pop(); }],
    ["7 códigos", (c) => { c.profiles[0].keys[0].action = { type: "keys", mods: 0, codes: [4, 5, 6, 7, 8, 9, 10] }; }],
    ["brillo 101", (c) => { c.brightness = 101; }],
    ["sleep 241", (c) => { c.sleep_min = 241; }],
    ["pasos 0", (c) => { c.steps_per_detent = 0; }],
    ["label de 17", (c) => { c.profiles[0].keys[0].label = "x".repeat(17); }],
    ["nombre de 25", (c) => { c.profiles[0].name = "x".repeat(25); }],
    ["icono inválido", (c) => { c.profiles[0].keys[0].icon = "Mal Nombre"; }],
    ["texto de 257", (c) => { c.profiles[0].keys[0].action = { type: "text", text: "x".repeat(257) }; }],
    ["secuencia vacía", (c) => { c.profiles[0].keys[0].action = { type: "sequence", steps: [] }; }],
    ["delay 10001", (c) => { c.profiles[0].keys[0].action = { type: "sequence", steps: [{ delay: 10001 }] }; }],
    ["goto a perfil inexistente", (c) => { c.profiles[0].keys[0].action = { type: "profile", op: "goto", index: 5 }; }],
    ["layout desconocido", (c) => { (c as { layout: string }).layout = "fr"; }],
  ];
  for (const [name, mutate] of cases) {
    it(name, () => {
      const c = defaultConfig();
      mutate(c);
      expect(validateConfig(c).length).toBeGreaterThan(0);
    });
  }
});

describe("parseImported", () => {
  it("acepta una exportación válida", () => {
    const c = defaultConfig();
    expect(parseImported(JSON.stringify(c))).toEqual(c);
  });
  it("JSON roto da un error legible", () => expect(() => parseImported("{")).toThrow(/JSON/));
  it("otra versión da error", () => {
    const c = { ...defaultConfig(), version: 2 };
    expect(() => parseImported(JSON.stringify(c))).toThrow(/versi/i);
  });
});
