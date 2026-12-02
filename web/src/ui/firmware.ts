import type { IEspLoaderTerminal } from "esptool-js";
import { serialSupported } from "../hid";
import { h } from "./dom";

interface ManifestPart { path: string; offset: number }
interface Manifest { version: string; builds: { chipFamily: string; parts: ManifestPart[] }[] }

const LITTLEFS_OFFSET = 0x310000;
const BASE = "/firmware/";

async function loadManifest(): Promise<Manifest> {
  const r = await fetch(`${BASE}manifest.json`, { cache: "no-store" });
  if (!r.ok) throw new Error("No se encontró el firmware publicado en esta página.");
  return r.json();
}

/**
 * Flashea con esptool-js escribiendo SOLO las partes del manifiesto (eraseAll: false):
 * la configuración y los iconos guardados en el deck no se tocan.
 */
async function flash(port: SerialPort, parts: { data: Uint8Array; address: number }[], log: (s: string) => void, progress: (f: number) => void) {
  const { ESPLoader, Transport } = await import("esptool-js");  // se carga solo al actualizar
  const terminal: IEspLoaderTerminal = { clean() {}, writeLine: (d) => log(d), write: (d) => log(d) };
  const transport = new Transport(port, false);
  const loader = new ESPLoader({ transport, baudrate: 921600, terminal });
  try {
    const chip = await loader.main();
    if (!/ESP32-S3/i.test(chip)) throw new Error(`El chip detectado es ${chip}, no un ESP32-S3.`);
    const total = parts.reduce((n, p) => n + p.data.length, 0);
    const starts = parts.map((_, i) => parts.slice(0, i).reduce((n, p) => n + p.data.length, 0));
    await loader.writeFlash({
      fileArray: parts,
      flashMode: "keep",
      flashFreq: "keep",
      flashSize: "keep",
      eraseAll: false,
      compress: true,
      reportProgress: (i, written) => progress(Math.min(1, (starts[i] + written) / total)),
    });
    progress(1);
    await loader.after("hard_reset");
  } finally {
    await transport.disconnect().catch(() => {});
  }
}

export function firmwarePanel(opts: { connected: () => boolean; firmware: () => string | null; enterBootloader: () => Promise<void> }): HTMLElement {
  const status = h("p", { class: "hint", "aria-live": "polite" });
  const bar = h("progress", { max: 1, value: 0, hidden: true });
  const logBox = h("pre", { class: "log", hidden: true });
  const log = (s: string) => { logBox.hidden = false; logBox.textContent += s.endsWith("\n") ? s : s + "\n"; logBox.scrollTop = logBox.scrollHeight; };

  const available = h("p", {}, "Buscando firmware publicado…");
  let manifest: Manifest | null = null;
  loadManifest().then((m) => {
    manifest = m;
    const cur = opts.firmware();
    available.textContent = `Firmware disponible: ${m.version}` + (cur ? ` · en tu deck: ${cur}` : "");
  }).catch((e) => { available.textContent = e.message; });

  const step1 = h("button", { class: "secondary", type: "button", onclick: async () => {
    try {
      if (opts.connected()) await opts.enterBootloader();
      else {
        // Sin la conexión de arriba: abrir el puerto serie del deck a 1200 baudios lo reinicia en modo carga.
        status.textContent = "Elegí el puerto del Minideck en la ventana que se abre.";
        const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] });
        await port.open({ baudRate: 1200 }).catch(() => {});
        await port.close().catch(() => {});
      }
      status.textContent = 'Listo: el deck se reinició en modo carga. Ahora tocá el paso 2 y elegí "USB JTAG/serial debug unit".';
    } catch (e) {
      if ((e as Error).name === "NotFoundError") { status.textContent = ""; return; }
      status.textContent = `No se pudo: ${(e as Error).message}`;
    }
  } }, "1 · Reiniciar el deck en modo carga");

  const step2 = h("button", { class: "primary", type: "button", onclick: async () => {
    if (!manifest) return;
    try {
      const build = manifest.builds.find((b) => b.chipFamily === "ESP32-S3");
      if (!build) throw new Error("El manifiesto no tiene firmware para ESP32-S3.");
      if (build.parts.some((p) => p.offset >= LITTLEFS_OFFSET)) throw new Error("El firmware publicado escribiría sobre la configuración. Se canceló.");
      const port = await navigator.serial.requestPort({ filters: [{ usbVendorId: 0x303a }] });
      status.textContent = "Descargando firmware…";
      const parts = await Promise.all(build.parts.map(async (p) => {
        const r = await fetch(BASE + p.path, { cache: "no-store" });
        if (!r.ok) throw new Error(`No se pudo descargar ${p.path}`);
        return { data: new Uint8Array(await r.arrayBuffer()), address: p.offset };
      }));
      for (const p of parts) {
        if (p.address + p.data.length > LITTLEFS_OFFSET) throw new Error("El firmware publicado escribiría sobre la configuración. Se canceló.");
      }
      bar.hidden = false;
      status.textContent = "Escribiendo… no desenchufes el deck.";
      await flash(port, parts, log, (f) => { bar.value = f; });
      status.textContent = "¡Firmware actualizado! Si el deck no arranca solo en unos segundos, desenchufalo y volvé a enchufarlo. Después conectalo arriba.";
    } catch (e) {
      const msg = (e as Error).message ?? String(e);
      if ((e as Error).name === "NotFoundError") { status.textContent = ""; return; }
      status.textContent = /connect/i.test(msg)
        ? 'No respondió el modo carga. Tocá primero el paso 1 y después, en el paso 2, elegí "USB JTAG/serial debug unit" (no el otro puerto del deck). Si sigue sin andar, desenchufá el deck y enchufalo con BOOT apretado.'
        : `Error: ${msg}`;
    }
  } }, "2 · Elegir el puerto y actualizar");

  if (!serialSupported()) {
    return h("section", { class: "card" }, h("h2", {}, "Firmware"),
      h("p", { class: "warn" }, "Para actualizar el firmware hace falta Chrome o Edge de escritorio (Web Serial)."));
  }

  return h("section", { class: "card" },
    h("h2", {}, "Firmware"),
    available,
    h("ol", { class: "steps-list" },
      h("li", {}, "Tocá el paso 1 (si el deck no está conectado arriba, te pide elegir su puerto). Si no responde, desenchufalo y enchufalo de nuevo manteniendo BOOT apretado con un clip (agujero trasero)."),
      h("li", {}, 'En el paso 2 elegí "USB JTAG/serial debug unit". Solo se escribe el programa: tu configuración, iconos, fotos y GIF se conservan.')),
    h("div", { class: "row" }, step1, step2),
    bar, status, logBox);
}
