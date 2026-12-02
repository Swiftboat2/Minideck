// Protocolo de configuración del Minideck sobre HID vendor. Espejo de firmware/lib/core/src/protocol.h.
// Trama:     [cmd, seq, len(<=60), payload...]                       (63 bytes)
// Respuesta: [cmd|0x80, seq, len, status, more, datos(<=58)...]       (63 bytes)

export const MAX_MEDIA = 1048576;
const MEDIA_NAME = /^[a-z0-9_-]{1,32}\.(img|gif)$/;
export const FRAME = 63, MAX_PAYLOAD = 60, MAX_RESP = 58, ICON_BYTES = 4608, MAX_CONFIG = 32768;

export enum Cmd {
  HELLO = 1, GET_CONFIG, BEGIN_UPLOAD, DATA, COMMIT, LIST_ICONS, DELETE_ICON, SET_PROFILE, GET_LOG, REBOOT,
  ENTER_BOOTLOADER, FACTORY_RESET,
  LIST_MEDIA = 0x0e, DELETE_MEDIA, // 0x0d quedó reservado
}
export enum Status { OK, ERR_CRC, ERR_INVALID, ERR_NOSPACE, ERR_STATE, ERR_UNKNOWN_CMD, ERR_TOO_LARGE }

export const STATUS_TEXT: Record<Status, string> = {
  [Status.OK]: "OK",
  [Status.ERR_CRC]: "los datos llegaron dañados",
  [Status.ERR_INVALID]: "el dispositivo rechazó los datos",
  [Status.ERR_NOSPACE]: "no hay espacio en el dispositivo",
  [Status.ERR_STATE]: "la transferencia se interrumpió",
  [Status.ERR_UNKNOWN_CMD]: "el firmware no reconoce el comando (¿versión vieja?)",
  [Status.ERR_TOO_LARGE]: "los datos son demasiado grandes",
};

export interface Response { cmd: number; seq: number; status: Status; more: boolean; data: Uint8Array }
export interface Transport { send(frame: Uint8Array): Promise<void>; onFrame(cb: (f: Uint8Array) => void): void }

export class DeviceError extends Error {
  status?: Status;
  constructor(message: string, status?: Status) {
    super(message);
    this.status = status;
  }
}

const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
    t[n] = c >>> 0;
  }
  return t;
})();

export function crc32(data: Uint8Array, seed = 0): number {
  let c = ~seed >>> 0;
  for (let i = 0; i < data.length; i++) c = CRC_TABLE[(c ^ data[i]) & 0xff] ^ (c >>> 8);
  return ~c >>> 0;
}

export function encodeFrame(cmd: Cmd, seq: number, payload: Uint8Array): Uint8Array {
  if (payload.length > MAX_PAYLOAD) throw new Error(`payload de ${payload.length} bytes (máximo ${MAX_PAYLOAD})`);
  const f = new Uint8Array(FRAME);
  f[0] = cmd; f[1] = seq & 0xff; f[2] = payload.length;
  f.set(payload, 3);
  return f;
}

export function decodeResponse(f: Uint8Array): Response | null {
  if (f.length < 5 || !(f[0] & 0x80) || f[2] < 2) return null;
  const len = Math.min(f[2] - 2, MAX_RESP);
  return { cmd: f[0] & 0x7f, seq: f[1], status: f[3] as Status, more: f[4] === 1, data: f.slice(5, 5 + len) };
}

/** Comandos que escriben en la flash del deck: tienen más tiempo para responder. */
const SLOW_CMDS = new Set<Cmd>([Cmd.COMMIT, Cmd.FACTORY_RESET]);
const SLOW_TIMEOUT_MS = 10000;

/** Tiempo para el COMMIT: grabar 1 MB en la flash del deck lleva varios segundos (~30 ms por KB de margen). */
export function commitTimeoutMs(bytes: number) {
  return SLOW_TIMEOUT_MS + (bytes > 64 * 1024 ? Math.ceil(bytes / 1024) * 30 : 0);
}

const u32le = (v: number) => new Uint8Array([v & 0xff, (v >>> 8) & 0xff, (v >>> 16) & 0xff, (v >>> 24) & 0xff]);
const ICON_NAME = /^[a-z0-9_-]{1,32}$/;
const enc = new TextEncoder();
const dec = new TextDecoder();

interface Pending { cmd: number; seq: number; timeoutMs: number; chunks: Uint8Array[]; resolve: (d: Uint8Array) => void; reject: (e: Error) => void; timer: ReturnType<typeof setTimeout> }

export class Client {
  private seq = 0;
  private pending: Pending | null = null;
  private chain: Promise<unknown> = Promise.resolve();

  constructor(private t: Transport, private timeoutMs = 2000) {
    t.onFrame((f) => this.onFrame(f));
  }

  private onFrame(f: Uint8Array) {
    const r = decodeResponse(f);
    const p = this.pending;
    if (!r || !p || r.cmd !== p.cmd || r.seq !== p.seq) return;  // respuesta vieja o ajena
    if (r.status !== Status.OK) {
      this.finish();
      p.reject(new DeviceError(STATUS_TEXT[r.status] ?? `error ${r.status}`, r.status));
      return;
    }
    p.chunks.push(r.data);
    if (r.more) { this.arm(p); return; }
    this.finish();
    const out = new Uint8Array(p.chunks.reduce((n, c) => n + c.length, 0));
    let off = 0;
    for (const c of p.chunks) { out.set(c, off); off += c.length; }
    p.resolve(out);
  }

  private arm(p: Pending) {
    clearTimeout(p.timer);
    p.timer = setTimeout(() => {
      if (this.pending !== p) return;
      this.pending = null;
      p.reject(new DeviceError("El dispositivo no respondió a tiempo. ¿Se desconectó?"));
    }, p.timeoutMs);
  }

  private finish() {
    if (this.pending) clearTimeout(this.pending.timer);
    this.pending = null;
  }

  /** Envía una trama y espera su respuesta completa. Las peticiones se serializan. */
  request(cmd: Cmd, payload = new Uint8Array(0), timeoutOverrideMs?: number): Promise<Uint8Array> {
    const run = () => new Promise<Uint8Array>((resolve, reject) => {
      this.seq = (this.seq + 1) & 0xff;
      const timeoutMs = timeoutOverrideMs ?? (SLOW_CMDS.has(cmd) ? Math.max(this.timeoutMs, SLOW_TIMEOUT_MS) : this.timeoutMs);
      const p: Pending = { cmd, seq: this.seq, timeoutMs, chunks: [], resolve, reject, timer: setTimeout(() => {}, 0) };
      this.pending = p;
      this.arm(p);
      this.t.send(encodeFrame(cmd, this.seq, payload)).catch((e) => {
        this.finish();
        reject(new DeviceError(`No se pudo enviar al dispositivo: ${e instanceof Error ? e.message : e}`));
      });
    });
    const res = this.chain.then(run, run);
    this.chain = res.catch(() => {});
    return res;
  }

  async hello() {
    const d = await this.request(Cmd.HELLO);
    return { protocol: d[0], firmware: dec.decode(d.slice(1)) };
  }
  async getConfig() { return dec.decode(await this.request(Cmd.GET_CONFIG)); }
  async getLog() { return dec.decode(await this.request(Cmd.GET_LOG)); }
  async listIcons() {
    const s = dec.decode(await this.request(Cmd.LIST_ICONS));
    return s ? s.split("\n") : [];
  }

  private async upload(target: number, name: string, data: Uint8Array, onProgress?: (f: number) => void) {
    const begin = new Uint8Array(5 + name.length);
    begin[0] = target;
    begin.set(u32le(data.length), 1);
    begin.set(enc.encode(name), 5);
    await this.request(Cmd.BEGIN_UPLOAD, begin);
    for (let off = 0; off < data.length; off += MAX_PAYLOAD) {
      await this.request(Cmd.DATA, data.slice(off, off + MAX_PAYLOAD));
      onProgress?.(Math.min(1, (off + MAX_PAYLOAD) / data.length));
    }
    await this.request(Cmd.COMMIT, u32le(crc32(data)), Math.max(this.timeoutMs, commitTimeoutMs(data.length)));
    onProgress?.(1);
  }

  async putConfig(json: string, onProgress?: (f: number) => void) {
    const data = enc.encode(json);
    if (data.length === 0 || data.length > MAX_CONFIG) throw new DeviceError(`La configuración ocupa ${data.length} bytes (máximo ${MAX_CONFIG}).`);
    await this.upload(0, "", data, onProgress);
  }

  async putIcon(name: string, rgb565: Uint8Array, onProgress?: (f: number) => void) {
    if (!ICON_NAME.test(name)) throw new DeviceError(`Nombre de icono inválido: "${name}"`);
    if (rgb565.length !== ICON_BYTES) throw new DeviceError(`El icono debe tener ${ICON_BYTES} bytes`);
    await this.upload(1, name, rgb565, onProgress);
  }

  async putMedia(name: string, data: Uint8Array, onProgress?: (f: number) => void) {
    if (!MEDIA_NAME.test(name)) throw new DeviceError(`Nombre de archivo inválido: "${name}"`);
    if (data.length === 0 || data.length > MAX_MEDIA) throw new DeviceError(`El archivo ocupa ${data.length} bytes (máximo ${MAX_MEDIA}).`);
    await this.upload(2, name, data, onProgress);
  }

  async listMedia() {
    const s = dec.decode(await this.request(Cmd.LIST_MEDIA));
    return s ? s.split("\n") : [];
  }

  async deleteMedia(name: string) { await this.request(Cmd.DELETE_MEDIA, enc.encode(name)); }

  async deleteIcon(name: string) { await this.request(Cmd.DELETE_ICON, enc.encode(name)); }
  async setProfile(i: number) { await this.request(Cmd.SET_PROFILE, new Uint8Array([i])); }
  async reboot() { await this.request(Cmd.REBOOT); }
  async enterBootloader() { await this.request(Cmd.ENTER_BOOTLOADER); }
  async factoryReset() { await this.request(Cmd.FACTORY_RESET); }
}
