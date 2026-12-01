import { Client, FRAME, type Transport } from "./lib/protocol";

export const VENDOR_USAGE_PAGE = 0xff00;
export const VENDOR_REPORT_ID = 6;  // HID_REPORT_ID_VENDOR del core arduino-esp32

export const hidSupported = () => typeof navigator !== "undefined" && "hid" in navigator;
export const serialSupported = () => typeof navigator !== "undefined" && "serial" in navigator;

class HidTransport implements Transport {
  private cb: (f: Uint8Array) => void = () => {};
  constructor(private dev: HIDDevice) {
    dev.addEventListener("inputreport", (e) => {
      if (e.reportId !== VENDOR_REPORT_ID) return;
      const f = new Uint8Array(FRAME);
      f.set(new Uint8Array(e.data.buffer, e.data.byteOffset, Math.min(FRAME, e.data.byteLength)));
      this.cb(f);
    });
  }
  onFrame(cb: (f: Uint8Array) => void) { this.cb = cb; }
  async send(frame: Uint8Array) {
    const data = new Uint8Array(FRAME);
    data.set(frame);
    await this.dev.sendReport(VENDOR_REPORT_ID, data);
  }
}

export interface Connection { device: HIDDevice; client: Client; firmware: string }

async function open(device: HIDDevice): Promise<Connection> {
  if (!device.opened) await device.open();
  const client = new Client(new HidTransport(device));
  const { firmware } = await client.hello();
  return { device, client, firmware };
}

/** Pide al usuario el Minideck (diálogo del navegador) y abre la conexión. */
export async function connect(): Promise<Connection> {
  const [device] = await navigator.hid.requestDevice({ filters: [{ usagePage: VENDOR_USAGE_PAGE }] });
  if (!device) throw new Error("No se eligió ningún dispositivo.");
  return open(device);
}

/** Reconecta sin diálogo a un Minideck ya autorizado antes, si está enchufado. */
export async function reconnect(): Promise<Connection | null> {
  if (!hidSupported()) return null;
  const devices = await navigator.hid.getDevices();
  const dev = devices.find((d) => d.collections.some((c) => c.usagePage === VENDOR_USAGE_PAGE));
  return dev ? open(dev).catch(() => null) : null;
}

export function onDisconnect(device: HIDDevice, cb: () => void) {
  navigator.hid.addEventListener("disconnect", (e) => { if (e.device === device) cb(); });
}
