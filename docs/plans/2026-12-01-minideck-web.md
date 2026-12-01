# Minideck Web Configurator — Plan de implementación

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans. Steps use checkbox (`- [ ]`) syntax.

**Goal:** Página web estática (Chrome/Edge) que configura el Minideck por WebHID y actualiza su firmware con ESP Web Tools, desplegable en Vercel.

**Architecture:** Vite + TypeScript sin framework, en `web/`. La lógica sin navegador (tramas y CRC del protocolo, modelo/validación de la config, conversión de iconos a RGB565, códigos HID) vive en `web/src/lib` y se prueba con Vitest. `web/src/hid.ts` adapta WebHID; `web/src/ui/*` arma la interfaz. Los binarios del firmware se generan con `firmware/tools/make_manifest.py --out web/public/firmware` y se commitean (Vercel no compila firmware).

**Tech Stack:** Vite 6, TypeScript 5, Vitest, esp-web-tools (CDN, web component `<esp-web-install-button>`), @tabler/icons (SVG, MIT) para el set de iconos.

**Spec:** `docs/specs/2026-12-01-minideck-design.md` (5.4). Protocolo: `firmware/lib/core/src/protocol.h`. Formato de config: Task 4 del plan de firmware y `firmware/lib/core/src/config.cpp`.

## Global Constraints

- WebHID: filtro `{ usagePage: 0xFF00 }`; report ID del canal vendor = **6**; tramas de **63** bytes.
- Trama: `[cmd, seq, len(≤60), payload…]`; respuesta `[cmd|0x80, seq, len, status, more, datos(≤58)…]`.
- Comandos y status: idénticos a `protocol.h` (HELLO 0x01 … FACTORY_RESET 0x0C; OK 0 … ERR_TOO_LARGE 6).
- Config ≤ 32768 bytes; icono = 48×48 RGB565 **big-endian** = 4608 bytes; nombre de icono `[a-z0-9_-]{1,32}`.
- Los iconos se rasterizan sobre el color de fondo de celda del firmware **RGB565 0x18E3** (el firmware no tiene alfa).
- Validación de config idéntica al firmware: 1–8 perfiles, 9 teclas, ≤6 códigos, brightness 0–100, sleep_min 0–240, steps_per_detent 1–8, label ≤16, icon ≤32, name ≤24, text ≤256, path ≤200, secuencia 1–32 pasos, delay 0–10000, goto a perfil existente.
- Sitio desplegable en Vercel desde la raíz del repo con `vercel.json` (build en `web/`, salida `web/dist`).
- Textos de la interfaz en español rioplatense neutro.

## Review Focus

1. **Desconexión a mitad de una subida** → la UI muestra error claro y no queda colgada esperando respuesta (timeout). Test en Task 2.
2. **Respuesta con `seq` distinto o de otro comando** (respuestas viejas) → se ignora, no se toma como la respuesta actual. Test en Task 2.
3. **Imagen no cuadrada o con transparencia** para un icono → se encuadra centrada y la transparencia toma el color de celda. Test en Task 3.
4. **JSON importado de otra versión o roto** → error legible, la config cargada no cambia. Test en Task 3.
5. **Navegador sin WebHID** (Firefox/Safari) → aviso claro en lugar de un botón roto. Cubierto en Task 5 (verificación manual).

---

### Task 1: Proyecto Vite + Vercel

**Files:** `web/package.json`, `web/tsconfig.json`, `web/vite.config.ts`, `web/index.html`, `web/src/main.ts`, `vercel.json`, `.gitignore`

- [ ] `npm create`-equivalente a mano: Vite + TS, scripts `dev`, `build` (`tsc --noEmit && vite build`), `test` (`vitest run`).
- [ ] `vercel.json` en la raíz: `{"buildCommand":"cd web && npm ci && npm run build","outputDirectory":"web/dist","installCommand":"echo skip"}`.
- [ ] Verificar: `npm run build` → `web/dist/index.html` existe.
- [ ] Commit `feat(web): proyecto Vite y despliegue Vercel`.

### Task 2: Protocolo (tramas, CRC, transacciones)

**Files:** `web/src/lib/protocol.ts`, `web/src/lib/protocol.test.ts`

**Interfaces — Produces:**
```ts
export const FRAME = 63, MAX_PAYLOAD = 60, MAX_RESP = 58, ICON_BYTES = 4608, MAX_CONFIG = 32768;
export enum Cmd { HELLO = 1, GET_CONFIG, BEGIN_UPLOAD, DATA, COMMIT, LIST_ICONS, DELETE_ICON, SET_PROFILE, GET_LOG, REBOOT, ENTER_BOOTLOADER, FACTORY_RESET }
export enum Status { OK, ERR_CRC, ERR_INVALID, ERR_NOSPACE, ERR_STATE, ERR_UNKNOWN_CMD, ERR_TOO_LARGE }
export function crc32(data: Uint8Array, seed?: number): number;
export function encodeFrame(cmd: Cmd, seq: number, payload: Uint8Array): Uint8Array;  // 63 bytes
export interface Response { cmd: number; seq: number; status: Status; more: boolean; data: Uint8Array }
export function decodeResponse(frame: Uint8Array): Response | null;               // null si no es respuesta
export interface Transport { send(frame: Uint8Array): Promise<void>; onFrame(cb: (f: Uint8Array) => void): void }
export class DeviceError extends Error { status?: Status }
export class Client {
  constructor(t: Transport, timeoutMs?: number);   // default 2000
  hello(): Promise<{ protocol: number; firmware: string }>;
  getConfig(): Promise<string>; getLog(): Promise<string>; listIcons(): Promise<string[]>;
  putConfig(json: string, onProgress?: (f: number) => void): Promise<void>;
  putIcon(name: string, rgb565: Uint8Array, onProgress?: (f: number) => void): Promise<void>;
  deleteIcon(name: string): Promise<void>; setProfile(i: number): Promise<void>;
  reboot(): Promise<void>; enterBootloader(): Promise<void>; factoryReset(): Promise<void>;
}
```
- [ ] Tests (fake transport que simula el firmware): `crc32("123456789") = 0xCBF43926`; encode/decode ida y vuelta; `hello` parsea versión; `putConfig` parte en tramas de 60 y manda COMMIT con el CRC correcto; status ≠ OK → `DeviceError` con `status`; respuesta con `seq` distinto se ignora; sin respuesta → rechaza por timeout; `getConfig` concatena tramas con `more`.
- [ ] Ver fallar, implementar, ver pasar. Commit `feat(web): cliente del protocolo`.

### Task 3: Modelo de configuración, iconos y códigos HID

**Files:** `web/src/lib/config.ts`, `web/src/lib/keycodes.ts`, `web/src/lib/icons.ts`, tests `*.test.ts`

**Interfaces — Produces:** tipos `DeckConfig/Profile/KeySlot/Action` iguales al JSON del firmware; `validateConfig(c: unknown): string[]` (lista de errores, vacía = válida); `defaultConfig(): DeckConfig` (igual a `defaults.cpp`); `parseImported(text: string): DeckConfig` (lanza con mensaje legible); `KEYS: {code:number,label:string}[]`, `MODS`, `CONSUMER: {usage:number,label:string}[]`, `describeAction(a): string`; `rgbaToRgb565BE(rgba: Uint8ClampedArray, bg?: [number,number,number]): Uint8Array` (mezcla alfa sobre 0x18E3 por defecto), `fitSquare(w,h): {sx,sy,s}`.
- [ ] Tests: default pasa `validateConfig`; cada regla de Global Constraints rechaza su caso límite; `parseImported` de JSON roto/version 2 lanza; `rgbaToRgb565BE` de un píxel blanco opaco = `[0xFF,0xFF]`, transparente = bytes de 0x18E3 `[0x18,0xE3]`; `fitSquare(100,50)` centra.
- [ ] Commit `feat(web): modelo de config, iconos y códigos HID`.

### Task 4: WebHID + interfaz

**Files:** `web/src/hid.ts`, `web/src/ui/*.ts`, `web/src/style.css`, `web/index.html`, `web/src/icon-set.ts`

- [ ] `hid.ts`: `connect(): Promise<Client>` con `navigator.hid.requestDevice({filters:[{usagePage:0xFF00}]})`, `sendReport(6, frame)`, `inputreport` con `reportId 6`; desconexión → evento.
- [ ] UI: barra (conectar, estado, versión), lista de perfiles (agregar, renombrar, ordenar, borrar), grilla 3×3 con vista previa del deck (iconos), editor de acción por tecla y del encoder (cw/ccw/press/long_press), ajustes (brillo, apagado, pasos por clic, layout), importar/exportar JSON, botón Guardar en el deck (sube iconos que falten y la config), registro (GET_LOG), restablecer de fábrica con confirmación.
- [ ] Set de iconos incluido (Tabler, rasterizado a 48×48 en blanco sobre 0x18E3) con los nombres de `defaults.cpp`; subir imagen propia.
- [ ] Commit `feat(web): interfaz de configuración`.

### Task 5: Actualizar firmware y verificación

**Files:** `web/src/ui/firmware.ts`, `web/public/firmware/*`

- [ ] `python firmware/tools/make_manifest.py --out web/public/firmware`; botón `<esp-web-install-button manifest="/firmware/manifest.json">` con los dos pasos guiados (comando ENTER_BOOTLOADER, luego elegir el puerto nuevo).
- [ ] Aviso si `!('hid' in navigator)` o `!('serial' in navigator)`.
- [ ] Verificar: `npm test` verde, `npm run build` sin errores, abrir `vite preview` en el navegador y recorrer la UI sin dispositivo.
- [ ] Commit `feat(web): actualización de firmware desde la web`.
