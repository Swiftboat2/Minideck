import type { Action } from "./config";

export interface KeyDef { code: number; label: string }

const letters = Array.from({ length: 26 }, (_, i) => ({ code: 0x04 + i, label: String.fromCharCode(65 + i) }));
const digits = [..."1234567890"].map((d, i) => ({ code: 0x1e + i, label: d }));
const fkeys = [
  ...Array.from({ length: 12 }, (_, i) => ({ code: 0x3a + i, label: `F${i + 1}` })),
  ...Array.from({ length: 12 }, (_, i) => ({ code: 0x68 + i, label: `F${i + 13}` })),
];

/** Teclas por código HID (posición física; el símbolo depende del layout de Windows). */
export const KEYS: KeyDef[] = [
  ...letters,
  ...digits,
  { code: 0x28, label: "Enter" }, { code: 0x29, label: "Esc" }, { code: 0x2a, label: "Retroceso" },
  { code: 0x2b, label: "Tab" }, { code: 0x2c, label: "Espacio" },
  { code: 0x2d, label: "' ?" }, { code: 0x2e, label: "¿ ¡" }, { code: 0x2f, label: "´ ¨" }, { code: 0x30, label: "+ *" },
  { code: 0x31, label: "} ]" }, { code: 0x33, label: "Ñ" }, { code: 0x34, label: "{ [" }, { code: 0x35, label: "| °" },
  { code: 0x36, label: ", ;" }, { code: 0x37, label: ". :" }, { code: 0x38, label: "- _" }, { code: 0x64, label: "< >" },
  ...fkeys,
  { code: 0x46, label: "Impr Pant" }, { code: 0x47, label: "Bloq Despl" }, { code: 0x48, label: "Pausa" },
  { code: 0x49, label: "Insert" }, { code: 0x4a, label: "Inicio" }, { code: 0x4b, label: "Re Pág" },
  { code: 0x4c, label: "Supr" }, { code: 0x4d, label: "Fin" }, { code: 0x4e, label: "Av Pág" },
  { code: 0x4f, label: "→" }, { code: 0x50, label: "←" }, { code: 0x51, label: "↓" }, { code: 0x52, label: "↑" },
  { code: 0x39, label: "Bloq Mayús" }, { code: 0x65, label: "Menú" },
  ...Array.from({ length: 9 }, (_, i) => ({ code: 0x59 + i, label: `Num ${i + 1}` })),
  { code: 0x62, label: "Num 0" }, { code: 0x58, label: "Num Enter" },
];

export const MODS: { bit: number; label: string }[] = [
  { bit: 0x01, label: "Ctrl" }, { bit: 0x02, label: "Shift" }, { bit: 0x04, label: "Alt" },
  { bit: 0x08, label: "Win" }, { bit: 0x40, label: "AltGr" },
];

export const CONSUMER: { usage: number; label: string }[] = [
  { usage: 0xcd, label: "Play / Pausa" }, { usage: 0xb5, label: "Siguiente" }, { usage: 0xb6, label: "Anterior" },
  { usage: 0xb7, label: "Stop" }, { usage: 0xe2, label: "Mute" }, { usage: 0xe9, label: "Subir volumen" },
  { usage: 0xea, label: "Bajar volumen" }, { usage: 0x6f, label: "Subir brillo" }, { usage: 0x70, label: "Bajar brillo" },
  { usage: 0x192, label: "Calculadora" }, { usage: 0x194, label: "Explorador de archivos" },
  { usage: 0x223, label: "Navegador: inicio" }, { usage: 0x224, label: "Navegador: atrás" },
  { usage: 0x225, label: "Navegador: adelante" }, { usage: 0x227, label: "Navegador: recargar" },
];

export const ACTION_TYPES: { type: Action["type"]; label: string }[] = [
  { type: "none", label: "Sin acción" },
  { type: "keys", label: "Atajo de teclado" },
  { type: "media", label: "Multimedia" },
  { type: "text", label: "Escribir texto" },
  { type: "launch", label: "Abrir programa" },
  { type: "sequence", label: "Macro (secuencia)" },
  { type: "profile", label: "Cambiar de perfil" },
  { type: "scroll", label: "Desplazamiento (rueda)" },
  { type: "profile_menu", label: "Menú de perfiles" },
];

export const keyLabel = (code: number) => KEYS.find((k) => k.code === code)?.label ?? `0x${code.toString(16)}`;

export function comboLabel(mods: number, codes: number[]) {
  const parts = MODS.filter((m) => mods & m.bit).map((m) => m.label);
  return [...parts, ...codes.map(keyLabel)].join(" + ") || "—";
}

export function describeAction(a: Action): string {
  switch (a.type) {
    case "none": return "Sin acción";
    case "profile_menu": return "Menú de perfiles";
    case "keys": return comboLabel(a.mods, a.codes);
    case "media": return CONSUMER.find((c) => c.usage === a.usage)?.label ?? `Multimedia 0x${a.usage.toString(16)}`;
    case "text": return `Escribe “${a.text.length > 18 ? a.text.slice(0, 18) + "…" : a.text}”`;
    case "launch": return `Abre ${a.path}`;
    case "scroll": return `Rueda ${a.v >= 0 ? "+" : ""}${a.v}`;
    case "sequence": return `Macro de ${a.steps.length} pasos`;
    case "profile": return a.op === "next" ? "Perfil siguiente" : a.op === "prev" ? "Perfil anterior" : `Ir al perfil ${a.index + 1}`;
  }
}

// ---------- captura desde el teclado de la PC (KeyboardEvent.code -> HID) ----------
const CODE_MAP: Record<string, number> = {
  Enter: 0x28, Escape: 0x29, Backspace: 0x2a, Tab: 0x2b, Space: 0x2c, Minus: 0x2d, Equal: 0x2e,
  BracketLeft: 0x2f, BracketRight: 0x30, Backslash: 0x31, Semicolon: 0x33, Quote: 0x34, Backquote: 0x35,
  Comma: 0x36, Period: 0x37, Slash: 0x38, CapsLock: 0x39, PrintScreen: 0x46, ScrollLock: 0x47, Pause: 0x48,
  Insert: 0x49, Home: 0x4a, PageUp: 0x4b, Delete: 0x4c, End: 0x4d, PageDown: 0x4e,
  ArrowRight: 0x4f, ArrowLeft: 0x50, ArrowDown: 0x51, ArrowUp: 0x52, IntlBackslash: 0x64, ContextMenu: 0x65,
  NumpadEnter: 0x58, Numpad0: 0x62,
};
const MOD_MAP: Record<string, number> = {
  ControlLeft: 0x01, ShiftLeft: 0x02, AltLeft: 0x04, MetaLeft: 0x08,
  ControlRight: 0x01, ShiftRight: 0x02, AltRight: 0x40, MetaRight: 0x08,
};

export function hidFromKeyboardCode(code: string): number | null {
  let m: RegExpMatchArray | null;
  if ((m = code.match(/^Key([A-Z])$/))) return 0x04 + m[1].charCodeAt(0) - 65;
  if ((m = code.match(/^Digit([0-9])$/))) return m[1] === "0" ? 0x27 : 0x1e + Number(m[1]) - 1;
  if ((m = code.match(/^F([0-9]{1,2})$/))) {
    const n = Number(m[1]);
    if (n >= 1 && n <= 12) return 0x3a + n - 1;
    if (n >= 13 && n <= 24) return 0x68 + n - 13;
  }
  if ((m = code.match(/^Numpad([1-9])$/))) return 0x59 + Number(m[1]) - 1;
  return CODE_MAP[code] ?? null;
}

export const modFromKeyboardCode = (code: string): number => MOD_MAP[code] ?? 0;
