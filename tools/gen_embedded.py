#!/usr/bin/env python3
import hashlib
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ATLAS_DIR = os.path.join(ROOT, "build", "atlas")
PACK_OUT = os.path.join(ROOT, "build", "assets.pack")
C_OUT = os.path.join(ROOT, "build", "embedded_data.c")
SKIP_DIRS = {"item", "block", "atlas"}


def data_hash(data):
    return int.from_bytes(hashlib.sha256(data).digest()[:8], "little")


def read_meta(path):
    with open(path) as f:
        parts = f.read().split()
    return int(parts[0]), int(parts[1]), int(parts[2]), int(parts[3])


def collect_pack_files():
    rels = []
    assets_root = os.path.join(ROOT, "assets")
    for dirpath, dirnames, filenames in os.walk(assets_root):
        rel_dir = os.path.relpath(dirpath, ROOT)
        if rel_dir == "assets":
            dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
        for name in filenames:
            rel = os.path.join(rel_dir, name).replace(os.sep, "/")
            rels.append(rel)
    for name in os.listdir(os.path.join(ROOT, "core")):
        if name.endswith(".json") and not name.startswith("."):
            rels.append("core/" + name)
    rels.sort()
    return rels


def build_pack():
    rels = collect_pack_files()
    header_size = 8 + sum(2 + len(r.encode()) + 16 for r in rels)
    entries = []
    blob_parts = []
    offset = header_size
    for rel in rels:
        with open(os.path.join(ROOT, rel), "rb") as f:
            data = f.read()
        entries.append((rel, offset, len(data)))
        blob_parts.append(data)
        offset += len(data)
    out = [struct.pack("<4sI", b"PAK1", len(rels))]
    for rel, off, length in entries:
        path_bytes = rel.encode()
        out.append(struct.pack("<H", len(path_bytes)) + path_bytes)
        out.append(struct.pack("<QQ", off, length))
    out.extend(blob_parts)
    return b"".join(out)


def emit_atlas(lines, name):
    png_path = os.path.join(ATLAS_DIR, name + ".png")
    meta_path = os.path.join(ATLAS_DIR, name + ".meta")
    if not os.path.exists(png_path) or not os.path.exists(meta_path):
        return False
    with open(png_path, "rb") as f:
        data = f.read()
    sig, npaths, tpr, px = read_meta(meta_path)
    prefix = "providence_%s_atlas" % name
    lines.append("__asm__(")
    lines.append('".section .rodata\\n"')
    lines.append('".global %s_data\\n"' % prefix)
    lines.append('"%s_data:\\n"' % prefix)
    lines.append('".incbin \\"build/atlas/%s.png\\"\\n"' % name)
    lines.append(");")
    lines.append("extern const unsigned char %s_data[];" % prefix)
    lines.append(
        "const unsigned char *%s_png = %s_data;" % (prefix, prefix))
    lines.append(
        "const unsigned int %s_png_len = %dU;" % (prefix, len(data)))
    lines.append(
        "const unsigned long long %s_png_hash = %dULL;"
        % (prefix, data_hash(data)))
    lines.append(
        "const unsigned long long %s_sig = %dULL;" % (prefix, sig))
    lines.append("const int %s_npaths = %d;" % (prefix, npaths))
    lines.append("const int %s_tilesPerRow = %d;" % (prefix, tpr))
    lines.append("const int %s_pixelSize = %d;" % (prefix, px))
    lines.append("")
    return True


def main():
    lines = ["#include <stddef.h>", ""]
    if not emit_atlas(lines, "items"):
        return 0
    if not emit_atlas(lines, "blocks"):
        return 0
    pack = build_pack()
    if not (os.path.exists(PACK_OUT)
            and open(PACK_OUT, "rb").read() == pack):
        with open(PACK_OUT, "wb") as f:
            f.write(pack)
    lines.append("__asm__(")
    lines.append('".section .rodata\\n"')
    lines.append('".global providence_assets_pack_data\\n"')
    lines.append('"providence_assets_pack_data:\\n"')
    lines.append('".incbin \\"build/assets.pack\\"\\n"')
    lines.append(");")
    lines.append("extern const unsigned char providence_assets_pack_data[];")
    lines.append(
        "const unsigned char *providence_assets_pack = "
        "providence_assets_pack_data;")
    lines.append(
        "const unsigned int providence_assets_pack_len = %dU;" % len(pack))
    lines.append(
        "const unsigned long long providence_assets_pack_hash = %dULL;"
        % data_hash(pack))
    text = "\n".join(lines) + "\n"
    if os.path.exists(C_OUT) and open(C_OUT).read() == text:
        return 0
    with open(C_OUT, "w") as f:
        f.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
