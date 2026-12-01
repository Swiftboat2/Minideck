"""Copia los binarios del build a una carpeta y genera el manifest.json de ESP Web Tools.

Uso: python tools/make_manifest.py [--build .pio/build/deck] [--out dist] [--version 0.1.0]

Nunca incluye la partición LittleFS (0x310000): actualizar el firmware desde la web no borra
la configuración ni los iconos del usuario.
"""
import argparse
import json
import os
import shutil

LITTLEFS_OFFSET = 0x310000
PARTS = [("bootloader.bin", 0x0), ("partitions.bin", 0x8000), ("firmware.bin", 0x10000)]


def check_parts(parts):
    for name, offset in parts:
        if offset >= LITTLEFS_OFFSET:
            raise ValueError(f"{name} en 0x{offset:X} pisaría la partición de datos (LittleFS)")


def build_manifest(version):
    check_parts(PARTS)
    return {
        "name": "Minideck",
        "version": version,
        "new_install_prompt_erase": True,  # si es False, ESP Web Tools borra el chip entero
        "builds": [{"chipFamily": "ESP32-S3", "parts": [{"path": n, "offset": o} for n, o in PARTS]}],
    }


def write_dist(build_dir, out_dir, version):
    for name, _ in PARTS:
        src = os.path.join(build_dir, name)
        if not os.path.exists(src):
            raise FileNotFoundError(src)
    os.makedirs(out_dir, exist_ok=True)
    for name, _ in PARTS:
        shutil.copyfile(os.path.join(build_dir, name), os.path.join(out_dir, name))
    with open(os.path.join(out_dir, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(build_manifest(version), f, indent=2)


def main():
    here = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    ap = argparse.ArgumentParser()
    ap.add_argument("--build", default=os.path.join(here, ".pio", "build", "deck"))
    ap.add_argument("--out", default=os.path.join(here, "dist"))
    ap.add_argument("--version", default="0.1.0")
    a = ap.parse_args()
    write_dist(a.build, a.out, a.version)
    print(f"manifest y binarios en {a.out}")


if __name__ == "__main__":
    main()
