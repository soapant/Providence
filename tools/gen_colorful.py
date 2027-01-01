#!/usr/bin/env python3
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from apply_colors import (apply_color, file_sig, hex_to_rgb, normalize_luminance,
                          read_png_rgba, write_png_rgba)
from common import read_json

COLORS_PATH = 'core/colors_data.json'
FAMILIES_PATH = 'core/colorful_blocks.json'
BLOCK_OUT_DIR = 'assets/block/colorful'
DYE_OUT_DIR = 'assets/item/dyes'
DYE_BASE = 'assets/item/dyes/dye_base.png'
CACHE_PATH = 'core/.gen_colorful_cache.json'

FACE_KEYS = (('top', 'texTop'), ('side', 'texSide'), ('bottom', 'texBottom'))


def load_colors():
    data = read_json(COLORS_PATH, {}) or {}
    out = []
    for row in data.get('colors', []):
        cid = (row.get('id') or '').strip().lower()
        hexcol = (row.get('hex') or row.get('color') or '').strip().lower()
        if not cid or not hexcol:
            continue
        out.append((cid, hex_to_rgb(hexcol), hexcol))
    return out


def load_families():
    data = read_json(FAMILIES_PATH, {}) or {}
    out = []
    for row in data.get('families', []):
        name = (row.get('name') or '').strip()
        if not name:
            continue
        out.append(row)
    return out


def discovered_families():
    out = []
    if os.path.isdir(BLOCK_OUT_DIR):
        for f in sorted(os.listdir(BLOCK_OUT_DIR)):
            if f.endswith('_base.png'):
                out.append((f[:-len('_base.png')],
                            os.path.join(BLOCK_OUT_DIR, f)))
    return out


def family_faces(fam):
    faces = []
    tex = fam.get('tex')
    if tex:
        faces.append(('', tex))
    for suffix, key in FACE_KEYS:
        path = fam.get(key)
        if path:
            faces.append((f'_{suffix}', path))
    return faces


def render_output(base_rgba, rgb):
    return apply_color(normalize_luminance(base_rgba), rgb)


def generate(cache, base_path, out_path, rgb, hexcol, force):
    if not os.path.exists(base_path):
        print(f'missing base texture {base_path}')
        return
    sig = file_sig(base_path)
    entry = cache.get(out_path)
    up_to_date = (entry is not None and entry.get('sig') == sig
                  and entry.get('hex') == hexcol
                  and os.path.exists(out_path))
    if up_to_date and not force:
        return
    w, h, rgba = read_png_rgba(base_path)
    rendered = render_output(rgba, rgb)
    if os.path.exists(out_path) and not force:
        try:
            ow, oh, opx = read_png_rgba(out_path)
            if ow == w and oh == h and bytes(opx) == bytes(rendered):
                cache[out_path] = {'sig': sig, 'hex': hexcol}
                return
        except Exception:
            pass
    os.makedirs(os.path.dirname(out_path) or '.', exist_ok=True)
    write_png_rgba(out_path, w, h, rendered)
    cache[out_path] = {'sig': sig, 'hex': hexcol}
    print(out_path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--force', action='store_true')
    args = parser.parse_args()

    colors = load_colors()
    if not colors:
        print(f'no colors loaded from {COLORS_PATH}')
        return
    families = load_families()
    cache = {}
    if os.path.exists(CACHE_PATH):
        try:
            with open(CACHE_PATH, encoding='utf-8') as f:
                cache = json.load(f)
        except Exception:
            cache = {}

    seen = set()
    for fam in families:
        family = fam['name'].strip().lower()
        faces = family_faces(fam)
        if not faces:
            continue
        seen.add(family)
        for suffix, base_path in faces:
            for cid, rgb, hexcol in colors:
                out_path = f'{BLOCK_OUT_DIR}/{cid}_{family}{suffix}.png'
                generate(cache, base_path, out_path, rgb, hexcol, args.force)

    for family, base_path in discovered_families():
        if family in seen:
            continue
        seen.add(family)
        for cid, rgb, hexcol in colors:
            out_path = f'{BLOCK_OUT_DIR}/{cid}_{family}.png'
            generate(cache, base_path, out_path, rgb, hexcol, args.force)

    for cid, rgb, hexcol in colors:
        generate(cache, DYE_BASE, f'{DYE_OUT_DIR}/{cid}_dye.png', rgb, hexcol,
                 args.force)

    os.makedirs(os.path.dirname(CACHE_PATH) or '.', exist_ok=True)
    tmp = CACHE_PATH + '.tmp'
    with open(tmp, 'w', encoding='utf-8') as f:
        json.dump(cache, f, indent=2, sort_keys=True)
    os.replace(tmp, CACHE_PATH)


if __name__ == '__main__':
    main()
