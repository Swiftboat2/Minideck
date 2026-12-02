import { describe, expect, it } from "vitest";
import { Client, Cmd, commitTimeoutMs, crc32, decodeResponse, DeviceError, encodeFrame, FRAME, Status, type Transport } from "./protocol";

const enc = new TextEncoder();
const dec = new TextDecoder();

/** Dispositivo falso que responde como el firmware (lo justo para estas pruebas). */
class FakeDevice implements Transport {
  sent: Uint8Array[] = [];
  config = '{"version":1}';
  received = new Uint8Array(0);
  commitStatus = Status.OK;
  silent = false;
  slowCommitMs = 0;
  staleFirst = false;
  private cb: (f: Uint8Array) => void = () => {};

  onFrame(cb: (f: Uint8Array) => void) { this.cb = cb; }

  private reply(cmd: number, seq: number, status: Status, data = new Uint8Array(0), more = false) {
    const f = new Uint8Array(FRAME);
    f[0] = cmd | 0x80; f[1] = seq; f[2] = 2 + data.length; f[3] = status; f[4] = more ? 1 : 0;
    f.set(data, 5);
    queueMicrotask(() => this.cb(f));
  }

  async send(frame: Uint8Array) {
    expect(frame.length).toBe(FRAME);
    this.sent.push(frame);
    if (this.silent) return;
    const [cmd, seq, len] = frame;
    const pl = frame.slice(3, 3 + len);
    if (this.staleFirst) { this.staleFirst = false; this.reply(cmd, (seq + 100) & 0xff, Status.ERR_STATE); }
    switch (cmd) {
      case Cmd.HELLO: this.reply(cmd, seq, Status.OK, new Uint8Array([1, ...enc.encode("0.1.0")])); break;
      case Cmd.GET_CONFIG: {
        const d = enc.encode(this.config);
        for (let off = 0; off < d.length || off === 0; off += 58) {
          this.reply(cmd, seq, Status.OK, d.slice(off, off + 58), off + 58 < d.length);
          if (d.length === 0) break;
        }
        break;
      }
      case Cmd.BEGIN_UPLOAD: this.received = new Uint8Array(0); this.reply(cmd, seq, Status.OK); break;
      case Cmd.DATA: {
        const n = new Uint8Array(this.received.length + pl.length);
        n.set(this.received); n.set(pl, this.received.length); this.received = n;
        this.reply(cmd, seq, Status.OK);
        break;
      }
      case Cmd.COMMIT: {
        const crc = pl[0] | (pl[1] << 8) | (pl[2] << 16) | (pl[3] << 24);
        const ok = (crc >>> 0) === crc32(this.received);
        const st = ok ? this.commitStatus : Status.ERR_CRC;
        if (this.slowCommitMs) setTimeout(() => this.reply(cmd, seq, st), this.slowCommitMs);
        else this.reply(cmd, seq, st);
        break;
      }
      default: this.reply(cmd, seq, Status.OK);
    }
  }
}

describe("crc32", () => {
  it("valor de control", () => expect(crc32(enc.encode("123456789"))).toBe(0xcbf43926));
  it("incremental", () => {
    const d = enc.encode("123456789");
    expect(crc32(d.slice(4), crc32(d.slice(0, 4)))).toBe(0xcbf43926);
  });
});

describe("tramas", () => {
  it("encode arma cmd, seq, len y payload en 63 bytes", () => {
    const f = encodeFrame(Cmd.SET_PROFILE, 9, new Uint8Array([2]));
    expect(f.length).toBe(63);
    expect([f[0], f[1], f[2], f[3]]).toEqual([Cmd.SET_PROFILE, 9, 1, 2]);
  });
  it("encode rechaza payload > 60", () => expect(() => encodeFrame(Cmd.DATA, 0, new Uint8Array(61))).toThrow());
  it("decode lee status, more y datos", () => {
    const f = new Uint8Array(63); f.set([0x82, 4, 5, 0, 1, 65, 66, 67]);
    const r = decodeResponse(f)!;
    expect(r).toMatchObject({ cmd: 2, seq: 4, status: Status.OK, more: true });
    expect(dec.decode(r.data)).toBe("ABC");
  });
  it("decode ignora tramas que no son respuestas", () => expect(decodeResponse(new Uint8Array(63))).toBeNull());
});

describe("Client", () => {
  it("hello devuelve versiones", async () => {
    const c = new Client(new FakeDevice());
    expect(await c.hello()).toEqual({ protocol: 1, firmware: "0.1.0" });
  });

  it("getConfig concatena tramas", async () => {
    const d = new FakeDevice(); d.config = "x".repeat(150);
    expect(await new Client(d).getConfig()).toBe(d.config);
  });

  it("putConfig parte en tramas de 60 y el CRC coincide", async () => {
    const d = new FakeDevice();
    const json = "y".repeat(130);
    const progress: number[] = [];
    await new Client(d).putConfig(json, (p) => progress.push(p));
    expect(dec.decode(d.received)).toBe(json);
    expect(d.sent.filter((f) => f[0] === Cmd.DATA).length).toBe(3);
    expect(progress.at(-1)).toBe(1);
  });

  it("putIcon exige 4608 bytes y nombre válido", async () => {
    const c = new Client(new FakeDevice());
    await expect(c.putIcon("copy", new Uint8Array(10))).rejects.toThrow();
    await expect(c.putIcon("Mal Nombre", new Uint8Array(4608))).rejects.toThrow();
    await c.putIcon("copy", new Uint8Array(4608));
  });

  it("un status de error se convierte en DeviceError", async () => {
    const d = new FakeDevice(); d.commitStatus = Status.ERR_INVALID;
    const err = await new Client(d).putConfig("{}").catch((e) => e);
    expect(err).toBeInstanceOf(DeviceError);
    expect((err as DeviceError).status).toBe(Status.ERR_INVALID);
  });

  it("ignora respuestas con otro seq", async () => {
    const d = new FakeDevice(); d.staleFirst = true;
    expect((await new Client(d).hello()).firmware).toBe("0.1.0");
  });

  it("COMMIT tiene más tiempo que el resto (escribe en flash)", async () => {
    const d = new FakeDevice(); d.slowCommitMs = 150;
    await new Client(d, 50).putConfig("{}");
  });

  it("sin respuesta rechaza por timeout", async () => {
    const d = new FakeDevice(); d.silent = true;
    await expect(new Client(d, 50).hello()).rejects.toThrow(/tiempo/i);
  });
});

describe("medios", () => {
  it("putMedia sube con el destino 2 y el nombre", async () => {
    const dev = new FakeDevice();
    const c = new Client(dev);
    const data = new Uint8Array(150).map((_, i) => i);
    await c.putMedia("gato.gif", data);
    const begin = dev.sent.find((f) => f[0] === Cmd.BEGIN_UPLOAD)!;
    expect(begin[3]).toBe(2);
    expect(dec.decode(begin.slice(8, 3 + begin[2]))).toBe("gato.gif");
    expect(dev.received).toEqual(data);
  });
  it("putMedia rechaza nombres inválidos y archivos de más de 1 MB", async () => {
    const c = new Client(new FakeDevice());
    await expect(c.putMedia("Gato.GIF", new Uint8Array(10))).rejects.toThrow();
    await expect(c.putMedia("a.gif", new Uint8Array(1048577))).rejects.toThrow();
  });
  it("listMedia y deleteMedia usan sus comandos", async () => {
    const dev = new FakeDevice();
    const c = new Client(dev);
    expect(await c.listMedia()).toEqual([]);
    await c.deleteMedia("gato.gif");
    expect(dev.sent.map((f) => f[0])).toEqual([Cmd.LIST_MEDIA, Cmd.DELETE_MEDIA]);
    expect(Cmd.LIST_MEDIA).toBe(0x0e);
    expect(Cmd.DELETE_MEDIA).toBe(0x0f);
  });
});

describe("commitTimeoutMs", () => {
  it("10 s para la config y crece con el tamaño de los medios (~30 ms por KB)", () => {
    expect(commitTimeoutMs(3000)).toBe(10000);
    expect(commitTimeoutMs(1048576)).toBe(10000 + 1024 * 30);
  });
});
