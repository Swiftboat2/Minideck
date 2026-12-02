import { describe, expect, it } from "vitest";
import { defaultConfig, defaultScreen, normalizeScreen, parseImported, setTemplate, TEMPLATES, validateConfig, type DeckConfig, type ScreenConfig } from "./config";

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

describe("remapProfileRefs", () => {
  it("al mover perfiles los goto siguen apuntando al mismo perfil", async () => {
    const { remapProfileRefs } = await import("./config");
    const c = defaultConfig();
    c.profiles[2].keys[0].action = { type: "profile", op: "goto", index: 0 };
    c.profiles[0].encoder.press = { type: "sequence", steps: [{ delay: 5 }] };
    // intercambia 0 y 1
    remapProfileRefs(c, (i) => (i === 0 ? 1 : i === 1 ? 0 : i));
    expect(c.profiles[2].keys[0].action).toEqual({ type: "profile", op: "goto", index: 1 });
  });
  it("al borrar el perfil destino el goto pasa a 'sin acción'", async () => {
    const { remapProfileRefs } = await import("./config");
    const c = defaultConfig();
    c.profiles[0].keys[0].action = { type: "profile", op: "goto", index: 2 };
    c.profiles[0].encoder.cw = { type: "profile", op: "goto", index: 1 };
    remapProfileRefs(c, (i) => (i === 1 ? null : i > 1 ? i - 1 : i));
    expect(c.profiles[0].keys[0].action).toEqual({ type: "profile", op: "goto", index: 1 });
    expect(c.profiles[0].encoder.cw).toEqual({ type: "none" });
  });
});

describe("validateConfig no explota con basura", () => {
  it("un paso con keys null da error legible", () => {
    const c = defaultConfig() as unknown as { profiles: { keys: { action: unknown }[] }[] };
    c.profiles[0].keys[0].action = { type: "sequence", steps: [{ keys: null }] };
    expect(() => validateConfig(c)).not.toThrow();
    expect(validateConfig(c).length).toBeGreaterThan(0);
  });
});

describe("pantalla", () => {
  const withScreen = (screen: unknown) => ({ ...defaultConfig(), screen }) as DeckConfig;
  it("sin bloque screen es válida (configs anteriores)", () => {
    const c = defaultConfig() as DeckConfig & { screen?: unknown };
    delete c.screen;
    expect(validateConfig(c)).toEqual([]);
  });
  it("la de fábrica muestra teclas + métricas en mitades", () => {
    expect(defaultScreen()).toEqual({
      template: "mitades", bg: "#000000", fg: "#ffffff",
      slots: [{ type: "keys" }, { type: "metrics", items: ["cpu", "gpu", "ram"] }],
    });
    expect(TEMPLATES.franja).toEqual([{ x: 0, y: 0, w: 320, h: 128 }, { x: 0, y: 128, w: 320, h: 44 }]);
  });
  it("acepta un GIF a pantalla completa", () => {
    expect(validateConfig(withScreen({ template: "una", bg: "#102030", fg: "#ffffff", slots: [{ type: "gif", name: "gato.gif" }] }))).toEqual([]);
  });
  const bad: [string, unknown][] = [
    ["plantilla desconocida", { template: "tres", slots: [{ type: "keys" }] }],
    ["huecos de más", { template: "una", slots: [{ type: "keys" }, { type: "keys" }] }],
    ["teclas en la franja", { template: "franja", slots: [{ type: "gif", name: "a.gif" }, { type: "keys" }] }],
    ["métricas vacías", { template: "una", slots: [{ type: "metrics", items: [] }] }],
    ["métrica desconocida", { template: "una", slots: [{ type: "metrics", items: ["disco"] }] }],
    ["nombre inválido", { template: "una", slots: [{ type: "image", name: "Foto.PNG" }] }],
    ["gif con extensión .img", { template: "una", slots: [{ type: "gif", name: "a.img" }] }],
    ["color inválido", { template: "una", bg: "rojo", slots: [{ type: "keys" }] }],
    ["tipo desconocido", { template: "una", slots: [{ type: "clock" }] }],
  ];
  for (const [name, screen] of bad) it(`rechaza ${name}`, () => expect(validateConfig(withScreen(screen)).length).toBeGreaterThan(0));
});

describe("pantalla: casos borde", () => {
  it('"screen": null vale como ausente (igual que el firmware)', () => {
    expect(validateConfig({ ...defaultConfig(), screen: null } as unknown as DeckConfig)).toEqual([]);
  });
  it("cambiar de plantilla no deja dos grillas de teclas", () => {
    const s = { template: "una", bg: "#000000", fg: "#ffffff", slots: [{ type: "gif", name: "a.gif" }] } as ScreenConfig;
    setTemplate(s, "mitades");
    expect(s.slots).toEqual([{ type: "keys" }, { type: "metrics", items: ["cpu", "gpu", "ram"] }]);
  });
  it("conserva lo que entra igual y descarta fotos de otro tamaño", () => {
    const s = { template: "mitades", bg: "#000000", fg: "#ffffff", slots: [{ type: "metrics", items: ["vol"] }, { type: "image", name: "b.img" }] } as ScreenConfig;
    setTemplate(s, "franja");
    expect(s.slots[0]).toEqual({ type: "metrics", items: ["vol"] });
    expect(s.slots[1]).toEqual({ type: "metrics", items: ["cpu", "gpu", "ram"] });
  });
  it("normalizeScreen completa colores faltantes", () => {
    expect(normalizeScreen({ template: "una", slots: [{ type: "keys" }] } as unknown as ScreenConfig)).toMatchObject({ bg: "#000000", fg: "#ffffff" });
  });
});
