#!/usr/bin/env python3
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from apply_colors import read_png_rgba, write_png_rgba

FLUID_DIR = "assets/fluid"
SWATCH_SIZE = 16


def dominant_color(w, h, px):
    best_score = -1.0
    br = bg = bb = 255
    ar = ag = ab = ac = 0
    for i in range(w * h):
        r, g, b, a = px[i * 4:i * 4 + 4]
        if a < 16:
            continue
        ar += r
        ag += g
        ab += b
        ac += 1
        mx = max(r, g, b)
        mn = min(r, g, b)
        sat = 0.0 if mx == 0 else (mx - mn) / mx
        lum = (0.2126 * r + 0.7152 * g + 0.0722 * b) / 255.0
        score = sat * 0.75 + lum * 0.25
        if score > best_score:
            best_score = score
            br, bg, bb = r, g, b
    if ac > 0 and best_score < 0.05:
        br, bg, bb = ar // ac, ag // ac, ab // ac
    if br < 30 and bg < 30 and bb < 30 and ac > 0:
        br, bg, bb = ar // ac, ag // ac, ab // ac
    return br, bg, bb


def main():
    generated = 0
    for name in sorted(os.listdir(FLUID_DIR)):
        if not name.endswith(".png") or name.endswith("_fluid.png"):
            continue
        src = os.path.join(FLUID_DIR, name)
        out = os.path.join(FLUID_DIR, name[:-4] + "_fluid.png")
        try:
            w, h, px = read_png_rgba(src)
        except ValueError as e:
            print(f"WARN: {e}", file=sys.stderr)
            continue
        r, g, b = dominant_color(w, h, px)
        rgba = bytearray(bytes((r, g, b, 255)) * (SWATCH_SIZE * SWATCH_SIZE))
        if os.path.exists(out):
            try:
                ow, oh, opx = read_png_rgba(out)
                if ow == SWATCH_SIZE and oh == SWATCH_SIZE and bytes(opx) == bytes(rgba):
                    continue
            except ValueError:
                pass
        write_png_rgba(out, SWATCH_SIZE, SWATCH_SIZE, rgba)
        generated += 1
    print(f"fluid swatches: {generated} generated")


if __name__ == "__main__":
    main()
