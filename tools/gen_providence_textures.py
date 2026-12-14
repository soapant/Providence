#!/usr/bin/env python3
import argparse

from common import project_root, rel
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from apply_colors import png_matches, read_png_rgba, write_png_rgba


FORMS = [
    "ingot", "bolt", "dust_small", "dust_tiny", "foil", "gear", "gear_small", "lens",
    "nugget", "plate", "plate_dense", "plate_double", "ring", "rod",
    "rod_long", "rotor", "round", "screw", "small_parts", "spring",
    "spring_small", "wire_fine",
]

FORM_NAMES = {
    "ingot": "Ingot",
    "bolt": "Bolt",
    "dust_small": "Small Dust",
    "dust_tiny": "Tiny Dust",
    "foil": "Foil",
    "gear": "Gear",
    "gear_small": "Small Gear",
    "lens": "Lens",
    "nugget": "Nugget",
    "plate": "Plate",
    "plate_dense": "Dense Plate",
    "plate_double": "Double Plate",
    "ring": "Ring",
    "rod": "Rod",
    "rod_long": "Long Rod",
    "rotor": "Rotor",
    "round": "Round",
    "screw": "Screw",
    "small_parts": "Small Parts",
    "spring": "Spring",
    "spring_small": "Small Spring",
    "wire_fine": "Fine Wire",
}

LEVELS = range(1, 13)


def over(fg, bg):
    fa = fg[3] / 255.0
    ba = bg[3] / 255.0
    oa = fa + ba * (1.0 - fa)
    if oa <= 0.0:
        return (0, 0, 0, 0)
    out = []
    for c in range(3):
        out.append(int((fg[c] * fa + bg[c] * ba * (1.0 - fa)) / oa))
    out.append(int(oa * 255))
    return tuple(out)


def pixel(px, w, x, y):
    i = (y * w + x) * 4
    return (px[i], px[i + 1], px[i + 2], px[i + 3])


def alpha_bounds(px, w, h):
    minx, miny, maxx, maxy = w, h, -1, -1
    for y in range(h):
        for x in range(w):
            if px[(y * w + x) * 4 + 3] > 0:
                if x < minx:
                    minx = x
                if y < miny:
                    miny = y
                if x > maxx:
                    maxx = x
                if y > maxy:
                    maxy = y
    if maxx < 0:
        return (0, 0, w - 1, h - 1)
    return (minx, miny, maxx, maxy)


def stretched(px, w, h, bounds, x, y):
    minx, miny, maxx, maxy = bounds
    bw = maxx - minx + 1
    bh = maxy - miny + 1
    sx = min(w - 1, max(0, int((x - minx) * w / bw)))
    sy = min(h - 1, max(0, int((y - miny) * h / bh)))
    return pixel(px, w, sx, sy)


def opaque_field(px, w, h):
    opaque = [(x, y) for y in range(h) for x in range(w)
              if px[(y * w + x) * 4 + 3] > 0]
    field = [[(0, 0, 0, 0) for _ in range(w)] for _ in range(h)]
    if not opaque:
        return field
    for y in range(h):
        for x in range(w):
            bx, by = min(opaque, key=lambda p: (p[0] - x) ** 2 + (p[1] - y) ** 2)
            field[y][x] = pixel(px, w, bx, by)
    return field


def sample_field(field, bounds, src_bounds, x, y):
    minx, miny, maxx, maxy = bounds
    sminx, sminy, smaxx, smaxy = src_bounds
    bw = maxx - minx + 1
    bh = maxy - miny + 1
    sw = smaxx - sminx + 1
    sh = smaxy - sminy + 1
    sx = sminx + min(sw - 1, max(0, int((x - minx) * sw / bw)))
    sy = sminy + min(sh - 1, max(0, int((y - miny) * sh / bh)))
    return field[sy][sx]


def lum(c):
    return c[0] * 30 + c[1] * 59 + c[2] * 11


def damped(c):
    l = lum(c)
    return tuple(max(0, min(255, int(l + (v - l) * 0.75))) for v in c)

def palette_map(form_px, fw, fh, ingot_px, iw, ih):
    raw = {(ingot_px[i], ingot_px[i + 1], ingot_px[i + 2])
           for i in range(0, len(ingot_px), 4) if ingot_px[i + 3] > 0}
    vivid = {c for c in raw if max(c) - min(c) > 24}
    colors = sorted(vivid or raw, key=lum)
    colors = [tuple(int(g + (v - g) * 0.55) for v in c) for c in colors for g in [(c[0] + c[1] + c[2]) // 3]]
    if not colors:
        return bytes(form_px)
    lums = [lum((form_px[i], form_px[i + 1], form_px[i + 2]))
            for i in range(0, len(form_px), 4) if form_px[i + 3] > 0 and lum((form_px[i], form_px[i + 1], form_px[i + 2])) >= 32]
    lo, hi = (min(lums), max(lums)) if lums else (0, 255)
    out = bytearray(form_px)
    for i in range(0, len(form_px), 4):
        if form_px[i + 3] == 0:
            continue
        if hi <= lo:
            idx = len(colors) - 1
        else:
            idx = int((lum((form_px[i], form_px[i + 1], form_px[i + 2])) - lo) *
                      (len(colors) - 1) / (hi - lo))
        c = colors[idx]
        out[i:i + 3] = bytes(c)
    return bytes(out)


def blend(form_px, fw, fh, ingot_px, iw, ih, flip):
    if not flip:
        return palette_map(form_px, fw, fh, ingot_px, iw, ih)
    out = bytearray(fw * fh * 4)
    bounds = alpha_bounds(form_px, fw, fh)
    src_bounds = alpha_bounds(ingot_px, iw, ih)
    field = opaque_field(ingot_px, iw, ih)
    for y in range(fh):
        for x in range(fw):
            fp = pixel(form_px, fw, x, y)
            if fp[3] == 0:
                continue
            ip = sample_field(field, bounds, src_bounds, x, y)
            if flip:
                c = over(fp, ip)
            else:
                c = (ip[0], ip[1], ip[2], fp[3])
            i = (y * fw + x) * 4
            out[i] = c[0]
            out[i + 1] = c[1]
            out[i + 2] = c[2]
            out[i + 3] = fp[3]
    return bytes(out)


def main():
    root = project_root()
    ap = argparse.ArgumentParser()
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--flip", action="store_true",
                    help="Draw the form over the ingot instead of the ingot over the form")
    ap.add_argument("--ingot-dir", default=os.path.join(root, "assets", "item", "providence"))
    ap.add_argument("--form-dir", default=os.path.join(root, "assets", "item", "misc"))
    ap.add_argument("--block-base", default=os.path.join(root, "assets", "block", "ores", "block_base.png"))
    ap.add_argument("--items-out", default=os.path.join(root, "assets", "item", "providence"))
    ap.add_argument("--block-out", default=os.path.join(root, "assets", "block", "providence"))
    ap.add_argument("--json-out", default=os.path.join(root, "assets", "providence.json"))
    ap.add_argument("--blocks-out", default=os.path.join(root, "assets", "blocks.json"))
    args = ap.parse_args()

    os.makedirs(args.items_out, exist_ok=True)
    os.makedirs(args.block_out, exist_ok=True)

    items = []
    for level in LEVELS:
        ingot_path = os.path.join(args.ingot_dir, f"providence_{level}.png")
        if not os.path.exists(ingot_path):
            continue
        iw, ih, ingot_px = read_png_rgba(ingot_path)
        for form in FORMS:
            base_path = os.path.join(args.form_dir, f"{form}_base.png")
            if form == "ingot" and not os.path.exists(base_path):
                base_path = os.path.join(root, "assets", "item", "ores", "ingot_base.png")
            if form == "ingot" and not os.path.exists(base_path):
                base_path = os.path.join(root, "assets", "item", "ores", "ingot_base.png")
            if not os.path.exists(base_path):
                continue
            fw, fh, form_px = read_png_rgba(base_path)
            out_px = blend(form_px, fw, fh, ingot_px, iw, ih, args.flip)
            out_path = os.path.join(args.items_out,
                                    f"providence_{form}_{level}.png")
            if not (os.path.exists(out_path)
                    and png_matches(out_path, fw, fh, out_px)):
                write_png_rgba(out_path, fw, fh, out_px)
            display = f"Providence {level} {FORM_NAMES.get(form, form.replace('_', ' ').title())}"
            items.append({
                "name": display,
                "displayName": display,
                "icon": rel(out_path, root),
                "maxStack": 64,
                "type": "material",
            })

    core_base = os.path.join(args.ingot_dir, "core_base.png")
    if os.path.exists(core_base):
        cw, ch, core_px = read_png_rgba(core_base)
        for level in LEVELS:
            ingot_path = os.path.join(args.ingot_dir, f"providence_{level}.png")
            if not os.path.exists(ingot_path):
                continue
            iw, ih, ingot_px = read_png_rgba(ingot_path)
            out_px = blend(core_px, cw, ch, ingot_px, iw, ih, args.flip)
            out_path = os.path.join(args.items_out, f"providence_core_{level}.png")
            if not (os.path.exists(out_path)
                    and png_matches(out_path, cw, ch, out_px)):
                write_png_rgba(out_path, cw, ch, out_px)
            display = f"Providence {level} Core"
            items.append({
                "name": display,
                "displayName": display,
                "icon": rel(out_path, root),
                "maxStack": 64,
                "type": "material",
                "tags": "providence_core",
            })

    block_entries = []
    if os.path.exists(args.block_base):
        bw, bh, block_px = read_png_rgba(args.block_base)
        for level in LEVELS:
            ingot_path = os.path.join(args.ingot_dir, f"providence_{level}.png")
            if not os.path.exists(ingot_path):
                continue
            iw, ih, ingot_px = read_png_rgba(ingot_path)
            out_px = blend(block_px, bw, bh, ingot_px, iw, ih, args.flip)
            out_path = os.path.join(args.block_out, f"providence_block_{level}.png")
            if not (os.path.exists(out_path)
                    and png_matches(out_path, bw, bh, out_px)):
                write_png_rgba(out_path, bw, bh, out_px)
            name = f"Providence {level} Block"
            tex = rel(out_path, root)
            block_entries.append({
                "name": name,
                "tex": tex,
                "solid": True,
                "hardness": 3.0,
            })
            items.append({
                "name": name,
                "displayName": name,
                "icon": tex,
                "maxStack": 64,
                "type": "block",
                "block": name,
            })

    os.makedirs(os.path.dirname(args.json_out) or ".", exist_ok=True)
    tmp = args.json_out + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"items": items}, f, indent=2)
        f.write("\n")
    os.replace(tmp, args.json_out)

    if block_entries and os.path.exists(args.blocks_out):
        with open(args.blocks_out, encoding="utf-8") as f:
            data = json.load(f)
        existing = data.get("blocks", []) if isinstance(data, dict) else data
        gen_names = {e["name"] for e in block_entries}
        blocks = [e for e in existing
                  if e.get("name") not in gen_names
                  and not (isinstance(e.get("tex", ""), str)
                           and e.get("tex", "").startswith("assets/block/providence/"))]
        blocks.extend(block_entries)
        blocks.sort(key=lambda e: e.get("name", ""))
        tmp = args.blocks_out + ".tmp"
        with open(tmp, "w", encoding="utf-8", newline="\n") as f:
            json.dump({"blocks": blocks}, f, indent=2)
            f.write("\n")
        os.replace(tmp, args.blocks_out)

    print(args.json_out)
    print(f"{len(items)} items")


if __name__ == "__main__":
    main()
