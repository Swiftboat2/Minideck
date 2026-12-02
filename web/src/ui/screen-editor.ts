// Sección "Pantalla": plantilla, qué va en cada hueco, colores, fotos/GIF y vista previa a escala real.
import { defaultScreen, METRICS, normalizeScreen, setTemplate, TEMPLATES, widgetsFor, type DeckConfig, type MetricName, type ScreenConfig, type TemplateName, type Widget } from "../lib/config";
import { mediaName } from "../lib/media";
import { convertGif, convertImage } from "../media-convert";
import { h, toast } from "./dom";

export interface PendingMedia { bytes: Uint8Array; previewUrl: string }

export interface ScreenCtx {
  cfg: () => DeckConfig;
  changed: () => void;
  pending: Map<string, PendingMedia>;  // archivos preparados en esta sesión (con vista previa)
  deviceMedia: () => Set<string>;       // archivos que ya están en el deck
  profileName: () => string;
  busy: () => boolean;                 // guardando en el deck: no se toca la pantalla
}

const TEMPLATE_LABEL: Record<TemplateName, string> = { una: "Una sola", mitades: "Dos mitades", franja: "Grande + franja" };
const TYPE_LABEL: Record<Widget["type"], string> = { image: "Foto", gif: "GIF", metrics: "Métricas de la PC", keys: "Teclas del perfil" };
const METRIC_LABEL: Record<MetricName, string> = { cpu: "CPU", gpu: "GPU", ram: "RAM", vol: "Volumen" };
const SLOT_NAME: Record<TemplateName, string[]> = { una: ["Pantalla completa"], mitades: ["Mitad izquierda", "Mitad derecha"], franja: ["Grande (arriba)", "Franja (abajo)"] };

export const screenOf = (c: DeckConfig): ScreenConfig => normalizeScreen((c.screen ??= defaultScreen()));

function preview(ctx: ScreenCtx): HTMLElement {
  const s = screenOf(ctx.cfg());
  const rects = TEMPLATES[s.template];
  return h("div", { class: "screen-preview", style: `background:${s.bg};color:${s.fg}`, "aria-label": "Vista previa de la pantalla", role: "img" },
    rects.map((r, i) => {
      const w = s.slots[i];
      const box = h("div", { class: "slot", style: `left:${r.x}px;top:${r.y}px;width:${r.w}px;height:${r.h}px` });
      if (!w) return box;
      if (w.type === "image" || w.type === "gif") {
        const p = ctx.pending.get(w.name);
        if (p) box.append(h("img", { src: p.previewUrl, alt: "", width: r.w, height: r.h }));
        else box.append(h("span", { class: "slot-msg" }, ctx.deviceMedia().has(w.name) ? `${TYPE_LABEL[w.type]} guardado en el deck` : "Elegí un archivo"));
      } else if (w.type === "keys") {
        const cell = Math.floor(Math.min(r.w, r.h) / 3);
        box.append(h("div", { class: "mini-keys", style: `grid-template-columns:repeat(3,${cell - 2}px);grid-auto-rows:${cell - 2}px` },
          Array.from({ length: 9 }, () => h("span", {}))));
      } else {
        const items = w.items.map((m) => `${METRIC_LABEL[m]} 42%`);
        box.append(r.h < 80
          ? h("span", { class: "slot-line" }, items.join("   "))
          : h("div", { class: "slot-metrics" }, h("strong", {}, ctx.profileName()), items.map((t) => h("div", {}, t))));
      }
      return box;
    }));
}

async function pickFile(ctx: ScreenCtx, slot: number, kind: "image" | "gif", file: File) {
  const s = screenOf(ctx.cfg());
  const r = TEMPLATES[s.template][slot];
  try {
    toast(kind === "gif" ? "Preparando el GIF…" : "Preparando la foto…");
    const conv = kind === "gif" ? await convertGif(file, r.w, r.h, s.bg) : await convertImage(file, r.w, r.h, s.bg);
    // la conversión tarda: si mientras tanto cambió la plantilla, se cargó otra config o se está guardando,
    // el resultado ya no corresponde a ese hueco y se descarta
    const now = screenOf(ctx.cfg());
    if (now !== s || TEMPLATES[s.template][slot] !== r || ctx.busy()) {
      if (conv.previewUrl.startsWith("blob:")) URL.revokeObjectURL(conv.previewUrl);
      toast("La pantalla cambió mientras se preparaba el archivo; elegilo de nuevo.", "error");
      return;
    }
    const name = mediaName(file.name, kind === "gif" ? "gif" : "img");
    const prev = s.slots[slot];
    if ((prev.type === "image" || prev.type === "gif") && ctx.pending.has(prev.name)) {
      const old = ctx.pending.get(prev.name)!;
      if (old.previewUrl.startsWith("blob:")) URL.revokeObjectURL(old.previewUrl);
      ctx.pending.delete(prev.name);
    }
    ctx.pending.set(name, { bytes: conv.bytes, previewUrl: conv.previewUrl });
    s.slots[slot] = { type: kind, name };
    if (conv.note) toast(conv.note, "info");
    toast(`Listo (${Math.round(conv.bytes.length / 1024)} KB). Guardá en el deck para verlo.`, "ok");
    ctx.changed();
  } catch (e) {
    toast(`No se pudo usar el archivo: ${(e as Error).message}`, "error");
  }
}

function slotEditor(ctx: ScreenCtx, i: number): HTMLElement {
  const s = screenOf(ctx.cfg());
  const r = TEMPLATES[s.template][i];
  const w = s.slots[i];
  const id = `slot-${i}`;
  const fileId = `${id}-file`;
  const typeSel = h("select", { id, onchange: (e: Event) => {
    const t = (e.target as HTMLSelectElement).value as Widget["type"];
    s.slots[i] = t === "metrics" ? { type: "metrics", items: ["cpu", "gpu", "ram"] } : t === "keys" ? { type: "keys" } : { type: t, name: "" };
    ctx.changed();
  } }, widgetsFor(r).map((t) => h("option", { value: t, selected: w.type === t }, TYPE_LABEL[t])));

  let extra: HTMLElement | null = null;
  if (w.type === "image" || w.type === "gif") {
    const kind = w.type;
    const lost = w.name && !ctx.pending.has(w.name) && !ctx.deviceMedia().has(w.name);
    extra = h("div", { class: "row" },
      h("input", { type: "file", id: fileId, class: "visually-hidden", accept: kind === "gif" ? "image/gif" : "image/*",
        onchange: (e: Event) => { const f = (e.target as HTMLInputElement).files?.[0]; if (f) void pickFile(ctx, i, kind, f); } }),
      h("label", { for: fileId, class: "button secondary" }, w.name && !lost ? "Cambiar archivo" : "Elegir archivo"),
      (() => {  // archivos que ya están en el deck: se pueden reusar sin volver a subirlos
        const ext = kind === "gif" ? ".gif" : ".img";
        const onDeck = [...ctx.deviceMedia()].filter((n) => n.endsWith(ext)).sort();
        if (!onDeck.length) return null;
        const selId = `${id}-ondeck`;
        return h("span", { class: "inline" },
          h("label", { for: selId, class: "visually-hidden" }, "Usar uno guardado en el deck"),
          h("select", { id: selId, onchange: (e: Event) => {
            const v = (e.target as HTMLSelectElement).value;
            if (v) { s.slots[i] = { type: kind, name: v }; ctx.changed(); }
          } },
            h("option", { value: "" }, "o usar uno del deck…"),
            onDeck.map((n) => h("option", { value: n, selected: n === w.name }, n))));
      })(),
      lost && h("span", { class: "hint warn" }, "Volvé a elegir el archivo (no está en el deck ni en esta página)."),
      h("span", { class: "hint" }, `${r.w} × ${r.h} px${kind === "gif" ? " · hasta 1 MB" : ""}`));
  } else if (w.type === "metrics") {
    const ws = w;
    extra = h("fieldset", { class: "checks" }, h("legend", { class: "visually-hidden" }, "Métricas"),
      METRICS.map((m) => h("label", {},
        h("input", { type: "checkbox", checked: ws.items.includes(m), onchange: (e: Event) => {
          const on = (e.target as HTMLInputElement).checked;
          const next = on ? METRICS.filter((x) => x === m || ws.items.includes(x)) : ws.items.filter((x) => x !== m);
          if (!next.length) { toast("Dejá al menos una métrica.", "error"); (e.target as HTMLInputElement).checked = true; return; }
          ws.items = next;
          ctx.changed();
        } }), ` ${METRIC_LABEL[m]}`)),
      h("p", { class: "hint" }, "Las métricas las manda el agente de Windows."));
  }
  return h("div", { class: "field slot-editor" }, h("label", { for: id }, SLOT_NAME[s.template][i]), typeSel, extra);
}

export function screenPanel(ctx: ScreenCtx): HTMLElement {
  const s = screenOf(ctx.cfg());
  const color = (id: string, label: string, key: "bg" | "fg") => h("label", { class: "color", for: id }, label,
    h("input", { id, type: "color", value: s[key], onchange: (e: Event) => { s[key] = (e.target as HTMLInputElement).value; ctx.changed(); } }));
  return h("section", { class: "card", "aria-label": "Pantalla" },
    h("h2", {}, "Pantalla"),
    preview(ctx),
    h("div", { class: "field" },
      h("span", { class: "label" }, "Plantilla"),
      h("div", { class: "segmented", role: "radiogroup", "aria-label": "Plantilla" },
        (Object.keys(TEMPLATES) as TemplateName[]).map((t) => h("button", {
          class: t === s.template ? "seg active" : "seg", role: "radio", "aria-checked": t === s.template ? "true" : "false",
          onclick: () => { if (t !== s.template) { setTemplate(s, t); ctx.changed(); } },
        }, TEMPLATE_LABEL[t])))),
    TEMPLATES[s.template].map((_, i) => slotEditor(ctx, i)),
    h("div", { class: "row" }, color("scr-bg", "Fondo", "bg"), color("scr-fg", "Texto", "fg")),
    h("p", { class: "hint" }, "Al girar la perilla o cambiar de perfil aparece un aviso encima durante un segundo y medio."));
}

/** Archivos que hay que subir antes de guardar la config, y errores si falta alguno. */
export function mediaToUpload(cfg: DeckConfig, pending: Map<string, PendingMedia>, onDevice: Set<string>) {
  const names = (cfg.screen?.slots ?? []).flatMap((w) => (w.type === "image" || w.type === "gif") ? [w.name] : []);
  const upload: string[] = [], missing: string[] = [];
  for (const n of names) {
    if (!n) missing.push("(sin elegir)");
    else if (pending.has(n) && !onDevice.has(n)) upload.push(n);
    else if (!onDevice.has(n)) missing.push(n);
  }
  return { upload, missing, referenced: new Set(names) };
}
