import { connect, hidSupported, onDisconnect, reconnect, type Connection } from "../hid";
import { BUILTIN, builtinIcon, iconFromFile, iconNameFromFile, type IconData } from "../icon-set";
import { defaultConfig, emptyProfile, MAX_PROFILES, parseImported, remapProfileRefs, validateConfig, type Action, type DeckConfig } from "../lib/config";
import { describeAction } from "../lib/keycodes";
import { actionEditor } from "./action-editor";
import { h, replace, toast } from "./dom";
import { firmwarePanel } from "./firmware";
import { mediaToUpload, screenPanel, type PendingMedia } from "./screen-editor";

type EncKey = "cw" | "ccw" | "press" | "long_press";
type Selection = { kind: "key"; i: number } | { kind: "enc"; k: EncKey };

const ENC_LABEL: Record<EncKey, string> = { cw: "Girar →", ccw: "Girar ←", press: "Clic", long_press: "Mantener" };
const STORAGE_KEY = "minideck.borrador";
const DIRTY_KEY = "minideck.borrador.sin-guardar";

const state = {
  cfg: loadDraft() ?? defaultConfig(),
  profile: 0,
  sel: { kind: "key", i: 0 } as Selection,
  conn: null as Connection | null,
  dirty: safeGet(DIRTY_KEY) === "1",
  busy: false,
  custom: new Map<string, IconData>(),   // iconos subidos por el usuario en esta sesión
  deviceIcons: new Set<string>(),         // iconos que ya están guardados en el deck
  pendingMedia: new Map<string, PendingMedia>(),  // fotos/GIF preparados en esta sesión
  deviceMedia: new Set<string>(),         // fotos/GIF que ya están en el deck
};

function safeGet(k: string): string | null {
  try { return localStorage.getItem(k); } catch { return null; }
}

/** Guarda el borrador local. `dirty` = tiene cambios que todavía no están en el deck. */
function saveDraft(dirty: boolean) {
  state.dirty = dirty;
  try {
    localStorage.setItem(STORAGE_KEY, JSON.stringify(state.cfg));
    localStorage.setItem(DIRTY_KEY, dirty ? "1" : "0");
  } catch { /* almacenamiento lleno o bloqueado: el borrador vive solo en memoria */ }
}

function loadDraft(): DeckConfig | null {
  try {
    const s = localStorage.getItem(STORAGE_KEY);
    return s ? parseImported(s) : null;
  } catch { return null; }
}

function changed(rerender = true) {
  saveDraft(true);
  if (rerender) render(); else renderDeck();
}

const profile = () => state.cfg.profiles[state.profile];

// ---------------- iconos ----------------
function iconImg(name: string, cls = "icon"): HTMLElement {
  if (!name) return h("span", { class: `${cls} empty` });
  const img = h("img", { class: cls, alt: "", width: 48, height: 48 });
  const custom = state.custom.get(name);
  if (custom) img.src = custom.dataUrl;
  else {
    const p = builtinIcon(name);
    if (p) p.then((d) => { img.src = d.dataUrl; }).catch(() => {});
    else return h("span", { class: `${cls} missing`, title: state.deviceIcons.has(name) ? "Guardado en el deck" : "Falta la imagen" }, name.slice(0, 6));
  }
  return img;
}

async function iconData(name: string): Promise<IconData | null> {
  return state.custom.get(name) ?? (await builtinIcon(name)) ?? null;
}

// ---------------- conexión ----------------
async function doConnect() {
  try {
    setConn(await connect());
    await pullFromDevice();
  } catch (e) {
    if ((e as Error).name !== "NotFoundError") toast(`No se pudo conectar: ${(e as Error).message}`, "error");
  }
}

function setConn(c: Connection | null) {
  state.conn = c;
  if (c) onDisconnect(c.device, () => { state.conn = null; toast("Se desconectó el Minideck.", "error"); render(); });
  render();
}

async function pullFromDevice() {
  const c = state.conn;
  if (!c) return;
  try {
    state.busy = true; render();
    // Los iconos del deck se leen siempre: hacen falta para guardar aunque se conserve el borrador.
    state.deviceIcons = new Set(await c.client.listIcons());
    // un firmware anterior a la pantalla personalizable no conoce el comando: sin medios
    state.deviceMedia = new Set(await c.client.listMedia().catch(() => [] as string[]));
    if (state.dirty && !confirm("Tenés cambios sin guardar en esta página. ¿Descartarlos y cargar la configuración del deck?\n\n(Cancelar = conservar tus cambios; después podés guardarlos en el deck.)")) {
      toast(`Conectado · firmware ${c.firmware}. Se conservan tus cambios sin guardar.`, "info");
      return;
    }
    state.cfg = parseImported(await c.client.getConfig());
    state.profile = 0;
    saveDraft(false);
    toast(`Conectado · firmware ${c.firmware}`, "ok");
  } catch (e) {
    toast(`No se pudo leer la configuración: ${(e as Error).message}`, "error");
  } finally {
    state.busy = false; render();
  }
}

async function saveToDevice() {
  const c = state.conn;
  if (!c) return;
  const errs = validateConfig(state.cfg);
  if (errs.length) { toast(`Hay errores en la configuración:\n${errs.slice(0, 5).join("\n")}`, "error"); return; }
  const needed = new Set(state.cfg.profiles.flatMap((p) => p.keys.map((k) => k.icon)).filter(Boolean));
  const missing = [...needed].filter((n) => !state.deviceIcons.has(n) || state.custom.has(n));
  const med = mediaToUpload(state.cfg, state.pendingMedia, state.deviceMedia);
  if (med.missing.length) { toast("Pantalla: falta elegir de nuevo una foto o GIF (no está en el deck ni en esta página).", "error"); return; }
  const steps = missing.length + med.upload.length + 1;
  state.busy = true; render();
  const progress = document.getElementById("save-progress") as HTMLProgressElement | null;
  try {
    let done = 0;
    for (const name of missing) {
      const d = await iconData(name);
      if (!d) {
        if (state.deviceIcons.has(name)) continue;
        throw new Error(`Falta la imagen del icono "${name}". Elegí otro o subilo de nuevo.`);
      }
      await c.client.putIcon(name, d.rgb565, (f) => { if (progress) progress.value = (done + f) / steps; });
      state.deviceIcons.add(name);
      done++;
    }
    for (const name of med.upload) {
      await c.client.putMedia(name, state.pendingMedia.get(name)!.bytes, (f) => { if (progress) progress.value = (done + f) / steps; });
      state.deviceMedia.add(name);
      done++;
    }
    await c.client.putConfig(JSON.stringify(state.cfg), (f) => { if (progress) progress.value = (done + f) / steps; });
    // limpieza: fotos/GIF que ya no usa la pantalla (si falla no importa, solo ocupan lugar)
    for (const name of [...state.deviceMedia].filter((n) => !med.referenced.has(n))) {
      await c.client.deleteMedia(name).then(() => state.deviceMedia.delete(name)).catch(() => {});
    }
    saveDraft(false);
    toast("Guardado en el Minideck.", "ok");
  } catch (e) {
    toast(`No se pudo guardar: ${(e as Error).message}`, "error");
  } finally {
    state.busy = false; render();
  }
}

// ---------------- encabezado ----------------
function header(): HTMLElement {
  const c = state.conn;
  return h("header", { class: "top" },
    h("div", { class: "brand" }, h("span", { class: "logo", "aria-hidden": "true" }, "▦"), h("h1", {}, "Minideck")),
    h("div", { class: "status" },
      c ? h("span", { class: "pill ok" }, `Conectado · v${c.firmware}`) : h("span", { class: "pill" }, "Sin conectar"),
      state.dirty && h("span", { class: "pill warn" }, "Cambios sin guardar")),
    h("div", { class: "actions" },
      !c && h("button", { class: "secondary", onclick: doConnect, disabled: !hidSupported() }, "Conectar"),
      c && h("button", { class: "secondary", onclick: pullFromDevice, disabled: state.busy }, "Leer del deck"),
      h("button", { class: "primary", onclick: saveToDevice, disabled: !c || state.busy }, state.busy ? "Trabajando…" : "Guardar en el deck"),
      state.busy && h("progress", { id: "save-progress", max: 1, value: 0 })));
}

// ---------------- perfiles ----------------
function profilesPanel(): HTMLElement {
  const ps = state.cfg.profiles;
  const move = (i: number, d: number) => {
    const j = i + d;
    if (j < 0 || j >= ps.length) return;
    [ps[i], ps[j]] = [ps[j], ps[i]];
    remapProfileRefs(state.cfg, (x) => (x === i ? j : x === j ? i : x));
    state.profile = j;
    changed();
  };
  return h("section", { class: "card profiles", "aria-label": "Perfiles" },
    h("h2", {}, "Perfiles"),
    h("ul", { role: "list" }, ps.map((p, i) =>
      h("li", { class: i === state.profile ? "active" : "" },
        h("button", { class: "link", onclick: () => { state.profile = i; render(); } }, p.name || `Perfil ${i + 1}`),
        h("span", { class: "tools" },
          h("button", { class: "icon-btn", "aria-label": "Subir", onclick: () => move(i, -1), disabled: i === 0 }, "↑"),
          h("button", { class: "icon-btn", "aria-label": "Bajar", onclick: () => move(i, 1), disabled: i === ps.length - 1 }, "↓"))))),
    h("div", { class: "row" },
      h("button", { class: "secondary", disabled: ps.length >= MAX_PROFILES, onclick: () => {
        ps.push(emptyProfile(`Perfil ${ps.length + 1}`)); state.profile = ps.length - 1; changed();
      } }, "+ Agregar"),
      h("button", { class: "secondary danger", disabled: ps.length <= 1, onclick: () => {
        if (!confirm(`¿Borrar el perfil "${profile().name}"?`)) return;
        const del = state.profile;
        ps.splice(del, 1);
        remapProfileRefs(state.cfg, (x) => (x === del ? null : x > del ? x - 1 : x));
        state.profile = Math.max(0, state.profile - 1); changed();
      } }, "Borrar")),
    h("label", { for: "pname" }, "Nombre del perfil"),
    h("input", { id: "pname", type: "text", maxlength: 24, value: profile().name,
      oninput: (e: Event) => { profile().name = (e.target as HTMLInputElement).value; changed(false); },
      onchange: () => render() }));
}

// ---------------- vista previa del deck ----------------
function deckPreview(): HTMLElement {
  const p = profile();
  const sel = state.sel;
  const keys = p.keys.map((k, i) =>
    h("button", { class: `key ${sel.kind === "key" && sel.i === i ? "selected" : ""}`, onclick: () => { state.sel = { kind: "key", i }; render(); },
      "aria-label": `Tecla ${i + 1}: ${k.label || describeAction(k.action)}` },
      iconImg(k.icon), h("span", { class: "label" }, k.label || describeAction(k.action))));
  const enc = (["ccw", "press", "cw", "long_press"] as EncKey[]).map((k) =>
    h("button", { class: `enc-btn ${sel.kind === "enc" && sel.k === k ? "selected" : ""}`, onclick: () => { state.sel = { kind: "enc", k }; render(); } },
      h("strong", {}, ENC_LABEL[k]), h("span", {}, describeAction(p.encoder[k]))));
  return h("section", { class: "card deck", "aria-label": "Vista del deck" },
    h("div", { class: "deck-top" },
      h("div", { class: "screen", "aria-hidden": "true" },
        h("div", { class: "screen-grid" }, p.keys.map((k) => iconImg(k.icon, "mini"))),
        h("div", { class: "screen-panel" }, h("strong", {}, p.name), h("span", {}, "CPU  GPU  RAM"))),
      h("div", { class: "knob-wrap" }, h("div", { class: "knob", "aria-hidden": "true" }), h("div", { class: "enc-grid" }, enc))),
    h("div", { class: "keys" }, keys));
}

function renderDeck() {
  const el = document.getElementById("deck");
  if (el) replace(el, deckPreview());
}

// ---------------- editor ----------------
function iconPicker(current: string, onPick: (name: string) => void): HTMLElement {
  const names = [...new Set([...state.custom.keys(), ...Object.keys(BUILTIN)])];
  const upload = h("input", { type: "file", accept: "image/*", class: "visually-hidden", id: "icon-upload", onchange: async (e: Event) => {
    const f = (e.target as HTMLInputElement).files?.[0];
    if (!f) return;
    try {
      const taken = new Set([...Object.keys(BUILTIN), ...state.custom.keys(), ...state.deviceIcons]);
      const name = iconNameFromFile(f.name, taken);
      state.custom.set(name, await iconFromFile(f));
      onPick(name);
    } catch (err) { toast((err as Error).message, "error"); }
  } });
  return h("div", { class: "icon-picker" },
    h("div", { class: "icon-grid", role: "listbox", "aria-label": "Iconos" },
      h("button", { class: `icon-opt ${current === "" ? "selected" : ""}`, title: "Sin icono", onclick: () => onPick("") }, h("span", { class: "icon empty" })),
      names.map((n) => h("button", { class: `icon-opt ${current === n ? "selected" : ""}`, title: n, onclick: () => onPick(n) }, iconImg(n)))),
    upload,
    h("label", { for: "icon-upload", class: "button secondary" }, "Subir imagen propia…"),
    h("p", { class: "hint" }, "Se recorta al centro y se reduce a 48×48. Las imágenes con transparencia toman el color de la tecla."));
}

function editorPanel(): HTMLElement {
  const p = profile();
  const sel = state.sel;
  if (sel.kind === "enc") {
    return h("section", { class: "card editor", "aria-label": "Editor" },
      h("h2", {}, `Perilla · ${ENC_LABEL[sel.k]}`),
      actionEditor(p.encoder[sel.k], state.cfg, (a: Action, soft?: boolean) => { p.encoder[sel.k] = a; changed(!soft); }, { allowMenu: true }));
  }
  const k = p.keys[sel.i];
  return h("section", { class: "card editor", "aria-label": "Editor" },
    h("h2", {}, `Tecla ${sel.i + 1}`),
    h("label", { for: "klabel" }, "Etiqueta (se ve en la pantalla si no hay icono)"),
    h("input", { id: "klabel", type: "text", maxlength: 16, value: k.label, oninput: (e: Event) => { k.label = (e.target as HTMLInputElement).value; changed(false); } }),
    actionEditor(k.action, state.cfg, (a: Action, soft?: boolean) => { k.action = a; changed(!soft); }),
    h("h3", {}, "Icono"),
    iconPicker(k.icon, (name) => { k.icon = name; changed(); }));
}

// ---------------- ajustes, respaldo, dispositivo ----------------
function settingsPanel(): HTMLElement {
  const c = state.cfg;
  const num = (id: string, label: string, min: number, max: number, get: () => number, set: (v: number) => void, hint?: string) =>
    h("div", { class: "field" },
      h("label", { for: id }, label),
      h("input", { id, type: "number", min, max, value: get(), onchange: (e: Event) => {
        const v = Number((e.target as HTMLInputElement).value);
        if (Number.isInteger(v) && v >= min && v <= max) { set(v); changed(); } else toast(`${label}: entre ${min} y ${max}`, "error");
      } }),
      hint && h("p", { class: "hint" }, hint));
  return h("section", { class: "card", "aria-label": "Ajustes" },
    h("h2", {}, "Ajustes"),
    h("div", { class: "field" },
      h("label", { for: "layout" }, "Distribución del teclado de Windows"),
      h("select", { id: "layout", onchange: (e: Event) => { c.layout = (e.target as HTMLSelectElement).value as DeckConfig["layout"]; changed(); } },
        h("option", { value: "es-la", selected: c.layout === "es-la" }, "Español (Latinoamérica)"),
        h("option", { value: "us", selected: c.layout === "us" }, "Inglés (EE. UU.)"),
        h("option", { value: "us-intl", selected: c.layout === "us-intl" }, "Inglés (EE. UU., internacional)")),
      h("p", { class: "hint" }, "Tiene que coincidir con la de Windows para que los textos salgan bien.")),
    num("bright", "Brillo de la pantalla (%)", 0, 100, () => c.brightness, (v) => { c.brightness = v; }),
    num("sleep", "Apagar la pantalla tras (minutos, 0 = nunca)", 0, 240, () => c.sleep_min, (v) => { c.sleep_min = v; }),
    num("steps", "Pasos del encoder por clic", 1, 8, () => c.steps_per_detent, (v) => { c.steps_per_detent = v; },
      "Si un clic de la perilla cuenta doble, probá 4; si a veces no cuenta, probá 2."));
}

function backupPanel(): HTMLElement {
  const input = h("input", { type: "file", accept: "application/json,.json", class: "visually-hidden", id: "import", onchange: async (e: Event) => {
    const f = (e.target as HTMLInputElement).files?.[0];
    if (!f) return;
    try {
      state.cfg = parseImported(await f.text());
      state.profile = 0;
      changed();
      toast("Configuración importada. Guardala en el deck para aplicarla.", "ok");
    } catch (err) { toast((err as Error).message, "error"); }
  } });
  return h("section", { class: "card", "aria-label": "Respaldo" },
    h("h2", {}, "Respaldo"),
    h("div", { class: "row" },
      h("button", { class: "secondary", onclick: () => {
        const blob = new Blob([JSON.stringify(state.cfg, null, 2)], { type: "application/json" });
        const a = h("a", { href: URL.createObjectURL(blob), download: "minideck-config.json" });
        a.click();
        setTimeout(() => URL.revokeObjectURL(a.href), 1000);
      } }, "Exportar JSON"),
      input, h("label", { for: "import", class: "button secondary" }, "Importar JSON"),
      h("button", { class: "secondary", onclick: () => {
        if (!confirm("¿Volver a la configuración de fábrica en esta página? (No toca el deck hasta que guardes.)")) return;
        state.cfg = defaultConfig(); state.profile = 0; changed();
      } }, "Config. de fábrica")),
    h("p", { class: "hint" }, "Los iconos propios no se incluyen en el JSON: se guardan en el deck."));
}

function devicePanel(): HTMLElement {
  const c = state.conn;
  const logBox = h("pre", { class: "log", hidden: true });
  return h("section", { class: "card", "aria-label": "Dispositivo" },
    h("h2", {}, "Dispositivo"),
    !c ? h("p", { class: "hint" }, "Conectá el deck para ver su registro o restablecerlo.") :
      h("div", { class: "row" },
        h("button", { class: "secondary", onclick: async () => {
          try { logBox.textContent = await c.client.getLog(); logBox.hidden = false; } catch (e) { toast((e as Error).message, "error"); }
        } }, "Ver registro"),
        h("button", { class: "secondary", onclick: async () => { await c.client.reboot().catch(() => {}); toast("Reiniciando…"); } }, "Reiniciar"),
        h("button", { class: "secondary danger", onclick: async () => {
          if (!confirm("Esto borra la configuración, los iconos y las fotos/GIF guardados en el deck. ¿Seguir?")) return;
          try { await c.client.factoryReset(); state.deviceIcons.clear(); state.deviceMedia.clear(); await pullFromDevice(); } catch (e) { toast((e as Error).message, "error"); }
        } }, "Restablecer de fábrica")),
    logBox);
}

let fwPanel: HTMLElement | null = null;

// ---------------- render ----------------
export function render() {
  const app = document.getElementById("app")!;
  const active = document.activeElement as HTMLElement | null;
  const focusId = active?.id;
  fwPanel ??= firmwarePanel({
    connected: () => Boolean(state.conn),
    firmware: () => state.conn?.firmware ?? null,
    enterBootloader: async () => {
      if (!state.conn) throw new Error("Conectá el deck primero (o usá el botón BOOT).");
      await state.conn.client.enterBootloader();
    },
  });
  const nodes: Node[] = [header()];
  if (!hidSupported()) nodes.push(h("div", { class: "banner" },
    "Tu navegador no permite conectar dispositivos USB (WebHID). Usá Chrome o Edge en una computadora. Igual podés preparar una configuración y exportarla."));
  nodes.push(h("main", { class: "layout" },
    h("div", { class: "col-left" }, profilesPanel(), settingsPanel()),
    h("div", { class: "col-center" }, h("div", { id: "deck" }, deckPreview()), screenPanel({
      cfg: () => state.cfg, changed: () => changed(), pending: state.pendingMedia,
      deviceMedia: () => state.deviceMedia, profileName: () => profile()?.name ?? "",
    }), backupPanel(), devicePanel(), fwPanel),
    h("div", { class: "col-right" }, editorPanel())));
  replace(app, ...nodes);
  if (focusId) document.getElementById(focusId)?.focus();
}

export async function start() {
  render();
  window.addEventListener("beforeunload", (e) => { if (state.dirty && state.conn) e.preventDefault(); });
  const c = await reconnect();
  if (c) { setConn(c); await pullFromDevice(); }
}
