# Minideck — Pantalla personalizable

> **Cambio (2026-12-02, pedido del usuario):** se cancelan la hora y la fecha. No hay widgets `clock`, `date` ni `clockdate`, ni comando `SET_TIME`, ni campo `t` en el agente. Los huecos admiten `image`, `gif`, `metrics` y `keys`. Donde este documento diga lo contrario, manda esta nota.

Aprobado por el usuario el 2026-12-02. Extiende `2026-12-01-minideck-design.md`.

## Intención

El usuario quiere decidir qué muestra la pantalla de 320×172: hora, fecha, una imagen, un GIF, las métricas de la
PC o las teclas del perfil, combinados a su gusto, o una sola cosa a pantalla completa. Hoy la pantalla es fija
(grilla de teclas + panel de métricas).

- **Objetivo:** una sola pantalla fija, armada desde la web con plantillas.
- **No objetivos:** varias pantallas que se pasan con la perilla; lienzo libre (arrastrar y redimensionar). Quedan
  para más adelante; el diseño no debe impedirlos.
- **Anti-objetivo:** que al actualizar el firmware cambie lo que el usuario ya ve sin que lo pida.

## Enfoques considerados

- **A. Plantillas (elegido).** Distribuciones fijas con huecos; en cada hueco se elige un contenido. Siempre queda
  prolijo en 320×172 y es poco código en firmware y web.
- **B. Lienzo libre.** Elementos posicionables y encimables. Más libertad, fácil de que quede desprolijo y bastante
  más trabajo. Se puede llegar después sin tirar A (las plantillas pasan a ser rectángulos predefinidos).

## Diseño

### Plantillas (decisión del usuario: plantillas, una sola pantalla fija)

| Plantilla | Huecos (x, y, w, h) |
|---|---|
| `una` | 0: (0, 0, 320, 172) |
| `mitades` | 0: (0, 0, 160, 172) · 1: (160, 0, 160, 172) |
| `franja` | 0: (0, 0, 320, 128) · 1: (0, 128, 320, 44) |

### Contenidos de un hueco

| Tipo | Opciones | Notas |
|---|---|---|
| `clock` | `h12`, `seconds`, `size` 1–3 | `--:--` si nunca llegó la hora |
| `date` | `size` 1–3 | "mar 2 dic" |
| `clockdate` | `h12`, `seconds`, `size` 1–3 | hora arriba, fecha abajo |
| `image` | `name` | RGB565 con cabecera de tamaño; se centra y recorta si no coincide |
| `gif` | `name` | GIF real guardado en la placa y decodificado en vivo |
| `metrics` | `items` ⊂ {cpu, gpu, ram, vol} | en huecos de menos de 80 px de alto, una sola línea |
| `keys` | — | grilla 3×3 del perfil activo; solo en huecos de ≥ 150 px de alto |

Colores globales `bg` y `fg` (`#rrggbb`). Lo que no esté en la config se toma por defecto.

### Configuración

Bloque nuevo y opcional `screen` en `config.json`:

```json
"screen": { "template": "mitades", "bg": "#000000", "fg": "#ffffff",
            "slots": [ { "type": "keys" }, { "type": "metrics", "items": ["cpu","gpu","ram"] } ] }
```

Si falta (configs anteriores), vale el valor por defecto de la tabla anterior: `mitades` con teclas + métricas, que es
lo que se ve hoy (anti-objetivo).

### Hora (propuesta aprobada)

- La placa no tiene RTC ni WiFi: la hora la mandan la PC y la placa la cuenta con `millis()`.
- El agente agrega `"t": <segundos epoch en hora local>` a su línea por segundo.
- La web manda un comando nuevo `SET_TIME` (0x0D, payload u32 LE, epoch local) al conectar.
- Sin ninguna de las dos desde el arranque: `--:--` y fecha vacía.

### Imágenes y GIF

- La web hace todo el trabajo pesado: recorta al tamaño del hueco ("cubrir"), convierte y sube.
  - Imagen → `[w u16 LE][h u16 LE]` + píxeles RGB565 big-endian.
  - GIF → se decodifica en el navegador (ImageDecoder), se escala al hueco y se re-codifica como GIF (gifenc).
    Tope 1 MB por archivo: si se pasa, baja cuadros por segundo y después recorta el final, y avisa antes de subir.
- Protocolo: destino de subida nuevo `TARGET_MEDIA` (2), nombre `[a-z0-9_-]{1,32}` + `.img` o `.gif`, tope 1 MB.
  Comandos nuevos `LIST_MEDIA` (0x0E) y `DELETE_MEDIA` (0x0F).
- Firmware: `/media/<nombre>`; el GIF se carga entero en PSRAM y se decodifica con AnimatedGIF, respetando el
  retardo de cada cuadro.

### Avisos temporales (propuesta aprobada)

Sobre cualquier diseño, durante 1,5 s: barra de volumen al girar la perilla, nombre del perfil al cambiarlo, y el
menú de perfiles mientras está abierto (como hoy). Se dibujan centrados encima de los huecos.

### Web

Sección nueva **Pantalla**: plantilla, contenido y opciones de cada hueco, colores, subida de imagen/GIF con
progreso, y vista previa a escala real que imita el render del firmware. Se guarda con el resto de la config.

## Lo que queda al implementador

Tipografías y tamaños exactos de cada `size`, colores de la barra de volumen y del aviso de perfil, nombres de
archivo generados por la web para los medios, y el aspecto de la vista previa (debe parecerse, no ser idéntica).
