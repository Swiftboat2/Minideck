import type { Action, DeckConfig, SeqStep } from "../lib/config";
import { ACTION_TYPES, CONSUMER, KEYS, MODS, comboLabel, hidFromKeyboardCode, modFromKeyboardCode } from "../lib/keycodes";
import { h } from "./dom";

function defaultFor(type: Action["type"]): Action {
  switch (type) {
    case "keys": return { type, mods: 0, codes: [] };
    case "media": return { type, usage: 0xcd };
    case "text": return { type, text: "" };
    case "launch": return { type, path: "" };
    case "scroll": return { type, v: 1, h: 0 };
    case "profile": return { type, op: "next", index: 0 };
    case "sequence": return { type, steps: [{ keys: { mods: 0, codes: [] } }] };
    default: return { type } as Action;
  }
}

/** Editor de combinación: modificadores + hasta 6 teclas, con captura desde el teclado. */
function comboEditor(mods: number, codes: number[], onChange: (mods: number, codes: number[]) => void): HTMLElement {
  const capture = h("button", { class: "secondary", type: "button" }, "Capturar del teclado");
  let capturing = false;
  capture.addEventListener("click", () => {
    if (capturing) return;
    capturing = true;
    capture.textContent = "Apretá la combinación…";
    capture.classList.add("capturing");
    let m = 0;
    const keys: number[] = [];
    const down = (e: KeyboardEvent) => {
      e.preventDefault();
      m |= modFromKeyboardCode(e.code);
      const k = hidFromKeyboardCode(e.code);
      if (k !== null && !keys.includes(k) && keys.length < 6) keys.push(k);
    };
    const up = (e: KeyboardEvent) => {
      e.preventDefault();
      if (!keys.length && !m) return;
      window.removeEventListener("keydown", down, true);
      window.removeEventListener("keyup", up, true);
      onChange(m, keys);
    };
    window.addEventListener("keydown", down, true);
    window.addEventListener("keyup", up, true);
  });

  const modBoxes = MODS.map((md) =>
    h("label", { class: "chip" },
      h("input", { type: "checkbox", checked: Boolean(mods & md.bit), onchange: (e: Event) => {
        const on = (e.target as HTMLInputElement).checked;
        onChange(on ? mods | md.bit : mods & ~md.bit, codes);
      } }),
      md.label));

  const keySelects = codes.map((c, i) =>
    h("span", { class: "key-pick" },
      h("select", { "aria-label": `Tecla ${i + 1}`, onchange: (e: Event) => {
        const n = [...codes]; n[i] = Number((e.target as HTMLSelectElement).value); onChange(mods, n);
      } }, KEYS.map((k) => h("option", { value: k.code, selected: k.code === c }, k.label))),
      h("button", { class: "icon-btn", type: "button", "aria-label": "Quitar tecla", onclick: () => onChange(mods, codes.filter((_, j) => j !== i)) }, "×")));

  return h("div", { class: "combo" },
    h("div", { class: "row" }, modBoxes),
    h("div", { class: "row" }, keySelects,
      codes.length < 6 && h("button", { class: "secondary", type: "button", onclick: () => onChange(mods, [...codes, 0x04]) }, "+ tecla"),
      capture),
    h("p", { class: "hint" }, `Envía: ${comboLabel(mods, codes)}`));
}

function stepEditor(s: SeqStep, onChange: (s: SeqStep, soft?: boolean) => void, onRemove: () => void): HTMLElement {
  const kind = "keys" in s ? "keys" : "text" in s ? "text" : "delay";
  const kindSel = h("select", { "aria-label": "Tipo de paso", onchange: (e: Event) => {
    const v = (e.target as HTMLSelectElement).value;
    onChange(v === "keys" ? { keys: { mods: 0, codes: [] } } : v === "text" ? { text: "" } : { delay: 100 });
  } },
    h("option", { value: "keys", selected: kind === "keys" }, "Atajo"),
    h("option", { value: "text", selected: kind === "text" }, "Texto"),
    h("option", { value: "delay", selected: kind === "delay" }, "Pausa"));
  let body: HTMLElement;
  if ("keys" in s) body = comboEditor(s.keys.mods, s.keys.codes, (mods, codes) => onChange({ keys: { mods, codes } }));
  else if ("text" in s) body = h("input", { type: "text", value: s.text, maxlength: 256, oninput: (e: Event) => onChange({ text: (e.target as HTMLInputElement).value }, true) });
  else body = h("label", { class: "inline" }, h("input", { type: "number", min: 0, max: 10000, value: s.delay, onchange: (e: Event) => onChange({ delay: Number((e.target as HTMLInputElement).value) }) }), " ms");
  return h("div", { class: "step" }, h("div", { class: "row" }, kindSel, h("button", { class: "icon-btn", type: "button", "aria-label": "Quitar paso", onclick: onRemove }, "×")), body);
}

/** Editor de una acción. `onChange` recibe la acción nueva; el llamador re-renderiza. */
export function actionEditor(a: Action, cfg: DeckConfig, onChange: (a: Action, soft?: boolean) => void, opts: { allowMenu?: boolean } = {}): HTMLElement {
  const types = ACTION_TYPES.filter((t) => opts.allowMenu || t.type !== "profile_menu");
  const typeSel = h("select", { id: "action-type", onchange: (e: Event) => onChange(defaultFor((e.target as HTMLSelectElement).value as Action["type"])) },
    types.map((t) => h("option", { value: t.type, selected: t.type === a.type }, t.label)));

  let body: HTMLElement | null = null;
  switch (a.type) {
    case "keys":
      body = comboEditor(a.mods, a.codes, (mods, codes) => onChange({ type: "keys", mods, codes }));
      break;
    case "media":
      body = h("select", { "aria-label": "Control multimedia", onchange: (e: Event) => onChange({ type: "media", usage: Number((e.target as HTMLSelectElement).value) }) },
        CONSUMER.map((c) => h("option", { value: c.usage, selected: c.usage === a.usage }, c.label)));
      break;
    case "text":
      body = h("div", {},
        h("textarea", { rows: 3, maxlength: 256, "aria-label": "Texto a escribir", oninput: (e: Event) => onChange({ type: "text", text: (e.target as HTMLTextAreaElement).value }, true) }, a.text),
        h("p", { class: "hint" }, "Se escribe con la distribución de teclado elegida en Ajustes. Los caracteres que no existan en esa distribución (emojis, etc.) se omiten."));
      break;
    case "launch":
      body = h("div", {},
        h("input", { type: "text", value: a.path, maxlength: 200, placeholder: "notepad  ·  calc  ·  https://…  ·  C:\\ruta\\programa.exe", "aria-label": "Programa o dirección",
          oninput: (e: Event) => onChange({ type: "launch", path: (e.target as HTMLInputElement).value }, true) }),
        h("p", { class: "hint" }, "Abre Ejecutar (Win+R), escribe esto y presiona Enter. Funciona sin ninguna app abierta."));
      break;
    case "scroll":
      body = h("label", { class: "inline" }, "Pasos de rueda ",
        h("input", { type: "number", min: -127, max: 127, value: a.v, onchange: (e: Event) => onChange({ type: "scroll", v: Number((e.target as HTMLInputElement).value), h: a.h }) }),
        h("span", { class: "hint" }, " (positivo = arriba)"));
      break;
    case "profile":
      body = h("div", { class: "row" },
        h("select", { "aria-label": "Operación", onchange: (e: Event) => onChange({ type: "profile", op: (e.target as HTMLSelectElement).value as "next", index: a.index }) },
          h("option", { value: "next", selected: a.op === "next" }, "Siguiente"),
          h("option", { value: "prev", selected: a.op === "prev" }, "Anterior"),
          h("option", { value: "goto", selected: a.op === "goto" }, "Ir a…")),
        a.op === "goto" && h("select", { "aria-label": "Perfil", onchange: (e: Event) => onChange({ type: "profile", op: "goto", index: Number((e.target as HTMLSelectElement).value) }) },
          cfg.profiles.map((p, i) => h("option", { value: i, selected: i === a.index }, p.name || `Perfil ${i + 1}`))));
      break;
    case "sequence":
      body = h("div", { class: "steps" },
        a.steps.map((s, i) => stepEditor(s,
          (ns, soft) => { const steps = [...a.steps]; steps[i] = ns; onChange({ type: "sequence", steps }, soft); },
          () => onChange({ type: "sequence", steps: a.steps.filter((_, j) => j !== i) }))),
        a.steps.length < 32 && h("button", { class: "secondary", type: "button", onclick: () => onChange({ type: "sequence", steps: [...a.steps, { delay: 100 }] }) }, "+ paso"));
      break;
    case "profile_menu":
      body = h("p", { class: "hint" }, "Abre la lista de perfiles en la pantalla: girá para elegir y soltá para confirmar.");
      break;
  }
  return h("div", { class: "action-editor" }, h("label", { for: "action-type" }, "Acción"), typeSel, body);
}
