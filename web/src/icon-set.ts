// Set de iconos incluido: Tabler Icons (MIT), rasterizados a 48x48 en blanco sobre el fondo de celda.
import { imageToIcon } from "./lib/icons";

// Solo los SVG del set incluido (lista literal: import.meta.glob no acepta variables).
const svgs = import.meta.glob("../node_modules/@tabler/icons/icons/outline/{activity,app-window,arrow-back-up,arrow-right,bolt,brand-chrome,brand-discord,brand-github,brand-spotify,brand-vscode,brand-youtube,brightness-down,brightness-up,calculator,calendar,camera,clipboard,code,copy,device-desktop,device-floppy,device-gamepad-2,folder,headphones,heart,home,language,layout-grid,lock,mail,microphone,microphone-off,moon,music,notes,player-pause,player-play,player-record,player-skip-back,player-skip-forward,player-stop,power,printer,refresh,scissors,screenshot,search,settings,star,sun,terminal-2,trash,video,volume,volume-2,volume-off,world,zoom-in,zoom-out}.svg", {
  query: "?raw",
  import: "default",
}) as Record<string, () => Promise<string>>;

/** nombre en el deck -> icono de Tabler. Los primeros son los que usa la config de fábrica. */
export const BUILTIN: Record<string, string> = {
  "copy": "copy", "paste": "clipboard", "undo": "arrow-back-up", "screenshot": "screenshot",
  "desktop": "device-desktop", "folder": "folder", "taskmgr": "activity", "lock": "lock",
  "next-profile": "arrow-right", "prev": "player-skip-back", "play": "player-play", "next": "player-skip-forward",
  "stop": "player-stop", "mute": "volume-off", "vol-up": "volume", "browser": "world",
  "vol-down": "volume-2", "pause": "player-pause", "mic": "microphone", "mic-off": "microphone-off",
  "camera": "camera", "video": "video", "record": "player-record", "settings": "settings", "terminal": "terminal-2",
  "code": "code", "home": "home", "search": "search", "mail": "mail", "calendar": "calendar", "music": "music",
  "headphones": "headphones", "gamepad": "device-gamepad-2", "discord": "brand-discord", "spotify": "brand-spotify",
  "youtube": "brand-youtube", "chrome": "brand-chrome", "vscode": "brand-vscode", "github": "brand-github",
  "bolt": "bolt", "star": "star", "heart": "heart", "cut": "scissors", "trash": "trash", "refresh": "refresh",
  "power": "power", "moon": "moon", "sun": "sun", "brightness-up": "brightness-up", "brightness-down": "brightness-down",
  "window": "app-window", "grid": "layout-grid", "save": "device-floppy", "print": "printer", "calculator": "calculator",
  "notes": "notes", "translate": "language", "zoom-in": "zoom-in", "zoom-out": "zoom-out",
};

export interface IconData { rgb565: Uint8Array; dataUrl: string; builtin: boolean }

function loadSvg(svg: string): Promise<HTMLImageElement> {
  const white = svg.replace(/currentColor/g, "#ffffff").replace(/width="24"/, 'width="96"').replace(/height="24"/, 'height="96"');
  const url = URL.createObjectURL(new Blob([white], { type: "image/svg+xml" }));
  return new Promise((resolve, reject) => {
    const img = new Image();
    img.onload = () => { URL.revokeObjectURL(url); resolve(img); };
    img.onerror = () => { URL.revokeObjectURL(url); reject(new Error("no se pudo cargar el SVG")); };
    img.src = url;
  });
}

const cache = new Map<string, Promise<IconData>>();

export function builtinIcon(name: string): Promise<IconData> | null {
  const tabler = BUILTIN[name];
  if (!tabler) return null;
  if (!cache.has(name)) {
    const key = `../node_modules/@tabler/icons/icons/outline/${tabler}.svg`;
    const load = svgs[key];
    if (!load) return null;
    cache.set(name, load().then(loadSvg).then((img) => imageToIcon(img, 8)).then((i) => ({ ...i, builtin: true })));
  }
  return cache.get(name)!;
}

/** Convierte un archivo de imagen del usuario en un icono del deck. */
export async function iconFromFile(file: File): Promise<IconData> {
  const url = URL.createObjectURL(file);
  try {
    const img = await new Promise<HTMLImageElement>((resolve, reject) => {
      const i = new Image();
      i.onload = () => resolve(i);
      i.onerror = () => reject(new Error("El archivo no es una imagen que el navegador pueda abrir."));
      i.src = url;
    });
    return { ...(await imageToIcon(img, 0)), builtin: false };
  } finally {
    URL.revokeObjectURL(url);
  }
}

/** Nombre válido para el deck a partir del nombre de archivo. */
export function iconNameFromFile(fileName: string, taken: Set<string>): string {
  const base = fileName.replace(/\.[^.]+$/, "").toLowerCase().normalize("NFD").replace(/[̀-ͯ]/g, "")
    .replace(/[^a-z0-9_-]+/g, "-").replace(/^-+|-+$/g, "").slice(0, 26) || "icono";
  let name = base, n = 2;
  while (taken.has(name)) name = `${base}-${n++}`.slice(0, 32);
  return name;
}
