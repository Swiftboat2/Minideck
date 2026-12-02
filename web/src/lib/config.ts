// Modelo de configuración: mismo JSON que firmware/lib/core/src/config.cpp.

export type Layout = "es-la" | "us" | "us-intl";
export type SeqStep = { keys: { mods: number; codes: number[] } } | { text: string } | { delay: number };
export type Action =
  | { type: "none" }
  | { type: "profile_menu" }
  | { type: "keys"; mods: number; codes: number[] }
  | { type: "text"; text: string }
  | { type: "launch"; path: string }
  | { type: "media"; usage: number }
  | { type: "scroll"; v: number; h: number }
  | { type: "profile"; op: "next" | "prev" | "goto"; index: number }
  | { type: "sequence"; steps: SeqStep[] };
export type ActionType = Action["type"];

export interface KeySlot { label: string; icon: string; action: Action }
export interface Profile {
  name: string;
  keys: KeySlot[];
  encoder: { cw: Action; ccw: Action; press: Action; long_press: Action };
}
export interface DeckConfig {
  version: 1;
  layout: Layout;
  brightness: number;
  sleep_min: number;
  steps_per_detent: number;
  profiles: Profile[];
  /** Opcional: sin él vale defaultScreen() (configs anteriores). */
  screen?: ScreenConfig;
}

// ---------- pantalla (mismo modelo que el firmware) ----------
export type TemplateName = "una" | "mitades" | "franja";
export type MetricName = "cpu" | "gpu" | "ram" | "vol";
export type Widget =
  | { type: "image"; name: string }
  | { type: "gif"; name: string }
  | { type: "metrics"; items: MetricName[] }
  | { type: "keys" };
export interface ScreenConfig { template: TemplateName; bg: string; fg: string; slots: Widget[] }
export interface Rect { x: number; y: number; w: number; h: number }

export const SCREEN_W = 320, SCREEN_H = 172;
export const TEMPLATES: Record<TemplateName, Rect[]> = {
  una: [{ x: 0, y: 0, w: 320, h: 172 }],
  mitades: [{ x: 0, y: 0, w: 160, h: 172 }, { x: 160, y: 0, w: 160, h: 172 }],
  franja: [{ x: 0, y: 0, w: 320, h: 128 }, { x: 0, y: 128, w: 320, h: 44 }],
};
export const METRICS: MetricName[] = ["cpu", "gpu", "ram", "vol"];
export const KEYS_MIN_HEIGHT = 150;
export const MEDIA_NAME_RE = /^[a-z0-9_-]{1,32}\.(img|gif)$/;

export function defaultScreen(): ScreenConfig {
  return { template: "mitades", bg: "#000000", fg: "#ffffff", slots: [{ type: "keys" }, { type: "metrics", items: ["cpu", "gpu", "ram"] }] };
}

/** Completa colores que falten (el firmware usa los mismos valores por defecto). */
export function normalizeScreen(s: ScreenConfig): ScreenConfig {
  s.bg ??= "#000000";
  s.fg ??= "#ffffff";
  return s;
}

const defaultWidget = (r: Rect, others: Widget[]): Widget =>
  r.h >= KEYS_MIN_HEIGHT && !others.some((w) => w.type === "keys") ? { type: "keys" } : { type: "metrics", items: ["cpu", "gpu", "ram"] };

/**
 * Cambia de plantilla conservando lo que sigue entrando igual. Una foto/GIF preparada para otro tamaño
 * se vería recortada, así que ese hueco vuelve a un contenido por defecto (sin repetir la grilla de teclas).
 */
export function setTemplate(s: ScreenConfig, t: TemplateName) {
  const old = TEMPLATES[s.template] ?? [], rects = TEMPLATES[t];
  const next: Widget[] = [];
  rects.forEach((r, i) => {
    const w = s.slots[i];
    const sameSize = old[i]?.w === r.w && old[i]?.h === r.h;
    const keep = w && widgetsFor(r).includes(w.type) && ((w.type !== "image" && w.type !== "gif") || sameSize) &&
      !(w.type === "keys" && next.some((x) => x.type === "keys"));
    next.push(keep ? w : defaultWidget(r, next));
  });
  s.slots = next;
  s.template = t;
}

/** Tipos que entran en un hueco de ese tamaño. */
export function widgetsFor(r: Rect): Widget["type"][] {
  return r.h >= KEYS_MIN_HEIGHT ? ["image", "gif", "metrics", "keys"] : ["image", "gif", "metrics"];
}

function checkScreen(s: unknown, errs: string[]) {
  const x = s as Partial<ScreenConfig> | null;
  if (!x || typeof x !== "object") { errs.push("Pantalla: formato inválido"); return; }
  const rects = TEMPLATES[x.template as TemplateName];
  if (!rects) { errs.push("Pantalla: plantilla desconocida"); return; }
  for (const k of ["bg", "fg"] as const)
    if (x[k] !== undefined && !(typeof x[k] === "string" && /^#[0-9a-fA-F]{6}$/.test(x[k] as string))) errs.push("Pantalla: color inválido (#rrggbb)");
  if (!Array.isArray(x.slots) || x.slots.length !== rects.length) { errs.push("Pantalla: la cantidad de huecos no coincide con la plantilla"); return; }
  x.slots.forEach((w, i) => {
    const where = `Pantalla, hueco ${i + 1}`;
    const t = (w as { type?: unknown })?.type;
    if (!widgetsFor(rects[i]).includes(t as Widget["type"])) {
      errs.push(t === "keys" ? `${where}: las teclas no entran en ese hueco` : `${where}: contenido desconocido`);
      return;
    }
    if (t === "image" || t === "gif") {
      const name = (w as { name?: unknown }).name;
      if (typeof name !== "string" || !MEDIA_NAME_RE.test(name) || !name.endsWith(t === "gif" ? ".gif" : ".img")) errs.push(`${where}: falta elegir el archivo`);
    }
    if (t === "metrics") {
      const items = (w as { items?: unknown }).items;
      if (!Array.isArray(items) || items.length === 0 || !items.every((m) => METRICS.includes(m))) errs.push(`${where}: elegí al menos una métrica`);
    }
  });
}

export const MAX_PROFILES = 8;
export const ICON_NAME_RE = /^[a-z0-9_-]{1,32}$/;
export const MOD = { CTRL: 0x01, SHIFT: 0x02, ALT: 0x04, GUI: 0x08, RALT: 0x40 } as const;
export const CC = { PLAY: 0xcd, NEXT: 0xb5, PREV: 0xb6, STOP: 0xb7, MUTE: 0xe2, VOL_UP: 0xe9, VOL_DOWN: 0xea } as const;

const isInt = (v: unknown, lo: number, hi: number) => Number.isInteger(v) && (v as number) >= lo && (v as number) <= hi;
const isStr = (v: unknown, max: number) => typeof v === "string" && [...new TextEncoder().encode(v)].length <= max;

function checkCodes(o: { mods?: unknown; codes?: unknown } | null, where: string, errs: string[]) {
  if (!o || typeof o !== "object") { errs.push(`${where}: atajo inválido`); return; }
  if (o.mods !== undefined && !isInt(o.mods, 0, 255)) errs.push(`${where}: modificadores inválidos`);
  if (!Array.isArray(o.codes)) { errs.push(`${where}: faltan teclas`); return; }
  if (o.codes.length > 6) errs.push(`${where}: más de 6 teclas a la vez`);
  if (!o.codes.every((c) => isInt(c, 0, 255))) errs.push(`${where}: código de tecla inválido`);
}

function checkAction(a: unknown, where: string, nProfiles: number, errs: string[]) {
  const x = a as Record<string, unknown> | null;
  if (!x || typeof x !== "object" || typeof x.type !== "string") { errs.push(`${where}: acción inválida`); return; }
  switch (x.type) {
    case "none": case "profile_menu": return;
    case "keys": checkCodes(x, where, errs); return;
    case "text": if (!isStr(x.text, 256)) errs.push(`${where}: texto de más de 256 bytes`); return;
    case "launch": if (!isStr(x.path, 200)) errs.push(`${where}: ruta de más de 200 bytes`); return;
    case "media": if (!isInt(x.usage, 1, 0xffff)) errs.push(`${where}: control multimedia inválido`); return;
    case "scroll": if (!isInt(x.v ?? 0, -127, 127) || !isInt(x.h ?? 0, -127, 127)) errs.push(`${where}: desplazamiento fuera de rango`); return;
    case "profile":
      if (!["next", "prev", "goto"].includes(x.op as string)) errs.push(`${where}: operación de perfil inválida`);
      if (!isInt(x.index ?? 0, 0, MAX_PROFILES - 1)) errs.push(`${where}: índice de perfil inválido`);
      else if (x.op === "goto" && (x.index as number) >= nProfiles) errs.push(`${where}: salta a un perfil que no existe`);
      return;
    case "sequence": {
      const steps = x.steps;
      if (!Array.isArray(steps) || steps.length < 1 || steps.length > 32) { errs.push(`${where}: la secuencia necesita 1 a 32 pasos`); return; }
      steps.forEach((s, i) => {
        const st = s as Record<string, unknown>;
        const w = `${where}, paso ${i + 1}`;
        if (st && typeof st === "object" && "keys" in st) checkCodes(st.keys as object, w, errs);
        else if (st && typeof st === "object" && "text" in st) { if (!isStr(st.text, 256)) errs.push(`${w}: texto de más de 256 bytes`); }
        else if (st && typeof st === "object" && "delay" in st) { if (!isInt(st.delay, 0, 10000)) errs.push(`${w}: pausa fuera de rango (0–10000 ms)`); }
        else errs.push(`${w}: paso inválido`);
      });
      return;
    }
    default: errs.push(`${where}: tipo de acción desconocido "${x.type}"`);
  }
}

/** Devuelve la lista de errores; vacía = válida. Mismas reglas que el firmware. */
export function validateConfig(c: unknown): string[] {
  const errs: string[] = [];
  const x = c as Partial<DeckConfig> | null;
  if (!x || typeof x !== "object") return ["La configuración no es un objeto"];
  if (x.version !== 1) errs.push("Versión de configuración no soportada");
  if (!["es-la", "us", "us-intl"].includes(x.layout as string)) errs.push("Distribución de teclado desconocida");
  if (!isInt(x.brightness, 0, 100)) errs.push("Brillo fuera de rango (0–100)");
  if (!isInt(x.sleep_min, 0, 240)) errs.push("Apagado de pantalla fuera de rango (0–240 min)");
  if (!isInt(x.steps_per_detent, 1, 8)) errs.push("Pasos por clic fuera de rango (1–8)");
  const ps = x.profiles;
  if (!Array.isArray(ps) || ps.length < 1 || ps.length > MAX_PROFILES) { errs.push("Tiene que haber entre 1 y 8 perfiles"); return errs; }
  ps.forEach((p, pi) => {
    const pw = `Perfil ${pi + 1}`;
    if (!isStr(p?.name, 24)) errs.push(`${pw}: nombre de más de 24 caracteres`);
    if (!Array.isArray(p?.keys) || p.keys.length !== 9) { errs.push(`${pw}: necesita 9 teclas`); return; }
    p.keys.forEach((k, ki) => {
      const kw = `${pw}, tecla ${ki + 1}`;
      if (!isStr(k?.label, 16)) errs.push(`${kw}: etiqueta de más de 16 bytes`);
      if (typeof k?.icon !== "string" || (k.icon !== "" && !ICON_NAME_RE.test(k.icon))) errs.push(`${kw}: nombre de icono inválido`);
      checkAction(k?.action, kw, ps.length, errs);
    });
    const e = p.encoder;
    if (!e) { errs.push(`${pw}: falta el encoder`); return; }
    (["cw", "ccw", "press", "long_press"] as const).forEach((k) => checkAction(e[k], `${pw}, encoder (${k})`, ps.length, errs));
  });
  if (x.screen != null) checkScreen(x.screen, errs);  // null = ausente, como en el firmware
  return errs;
}

/**
 * Reasigna las acciones "ir al perfil N" después de mover o borrar perfiles.
 * `map(viejo)` devuelve el índice nuevo, o null si el perfil se borró (la acción pasa a "sin acción").
 */
export function remapProfileRefs(c: DeckConfig, map: (oldIndex: number) => number | null) {
  const fix = (a: Action): Action => {
    if (a.type !== "profile" || a.op !== "goto") return a;
    const n = map(a.index);
    return n === null ? { type: "none" } : { ...a, index: n };
  };
  for (const p of c.profiles) {
    for (const k of p.keys) k.action = fix(k.action);
    for (const e of ["cw", "ccw", "press", "long_press"] as const) p.encoder[e] = fix(p.encoder[e]);
  }
}

export function parseImported(text: string): DeckConfig {
  let c: unknown;
  try { c = JSON.parse(text); } catch { throw new Error("El archivo no es un JSON válido."); }
  if ((c as { version?: unknown })?.version !== 1) throw new Error("El archivo es de otra versión de configuración.");
  const errs = validateConfig(c);
  if (errs.length) throw new Error(`La configuración tiene errores:\n• ${errs.slice(0, 8).join("\n• ")}`);
  return c as DeckConfig;
}

// ---------- configuración de fábrica (igual a firmware/lib/core/src/defaults.cpp) ----------
const keys = (mods: number, code: number): Action => ({ type: "keys", mods, codes: [code] });
const media = (usage: number): Action => ({ type: "media", usage });
const slot = (label: string, icon: string, action: Action): KeySlot => ({ label, icon, action });
const empty = (): KeySlot => slot("", "", { type: "none" });

export function emptyProfile(name: string): Profile {
  const k = Array.from({ length: 9 }, empty);
  k[8] = slot("Perfil", "next-profile", { type: "profile", op: "next", index: 0 });
  return {
    name,
    keys: k,
    encoder: { cw: media(CC.VOL_UP), ccw: media(CC.VOL_DOWN), press: media(CC.MUTE), long_press: { type: "profile_menu" } },
  };
}

export function defaultConfig(): DeckConfig {
  const g = emptyProfile("General");
  g.keys.splice(0, 8,
    slot("Copiar", "copy", keys(MOD.CTRL, 0x06)),
    slot("Pegar", "paste", keys(MOD.CTRL, 0x19)),
    slot("Deshacer", "undo", keys(MOD.CTRL, 0x1d)),
    slot("Captura", "screenshot", keys(MOD.GUI | MOD.SHIFT, 0x16)),
    slot("Escritorio", "desktop", keys(MOD.GUI, 0x07)),
    slot("Explorador", "folder", keys(MOD.GUI, 0x08)),
    slot("Tareas", "taskmgr", keys(MOD.CTRL | MOD.SHIFT, 0x29)),
    slot("Bloquear", "lock", keys(MOD.GUI, 0x0f)));
  const m = emptyProfile("Multimedia");
  m.keys.splice(0, 7,
    slot("Anterior", "prev", media(CC.PREV)),
    slot("Play", "play", media(CC.PLAY)),
    slot("Siguiente", "next", media(CC.NEXT)),
    slot("Stop", "stop", media(CC.STOP)),
    slot("Mute", "mute", media(CC.MUTE)),
    slot("Vol+", "vol-up", media(CC.VOL_UP)),
    slot("Navegador", "browser", { type: "launch", path: "msedge" }));
  return { version: 1, layout: "es-la", brightness: 80, sleep_min: 10, steps_per_detent: 4, profiles: [g, m, emptyProfile("Libre")], screen: defaultScreen() };
}
