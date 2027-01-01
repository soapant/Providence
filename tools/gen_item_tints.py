#!/usr/bin/env python3
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from apply_colors import (file_sig, hex_to_rgb, read_png_rgba, render_output,
                          write_png_rgba)

DATA_PATH = 'core/misc_data.json'
OUT_DIR = 'assets/item/tinted'
CACHE_PATH = 'core/.gen_item_tints_cache.json'


def normalize_name(name):
    out = []
    for ch in str(name or '').strip():
        if ch.isalnum():
            out.append(ch.lower())
        elif out and out[-1] != '_':
            out.append('_')
    return ''.join(out).strip('_')


def resolve_texture(path):
    path = str(path or '').strip().replace('\\', '/')
    if not path:
        return ''
    if os.path.exists(path):
        return path
    for cand in (f'assets/item/{path}', f'assets/item/{path}.png'):
        if os.path.exists(cand):
            return cand
    return ''


def load_rows():
    if not os.path.exists(DATA_PATH):
        return []
    with open(DATA_PATH, encoding='utf-8') as f:
        data = json.load(f)
    if isinstance(data, dict):
        data = data.get('items', [])
    return [row for row in data if isinstance(row, dict)]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--force', action='store_true')
    args = parser.parse_args()

    rows = load_rows()
    if not rows:
        return

    cache = {}
    if os.path.exists(CACHE_PATH):
        try:
            with open(CACHE_PATH, encoding='utf-8') as f:
                cache = json.load(f)
        except Exception:
            cache = {}

    cache_dirty = False
    for row in rows:
        name = normalize_name(row.get('name'))
        texture = resolve_texture(row.get('texture'))
        hexcol = str(row.get('hex') or row.get('color') or '').strip().lower()
        if not name or not texture or not hexcol:
            continue
        out_path = f'{OUT_DIR}/{name}.png'
        sig = file_sig(texture)
        floor = int(row.get('floor') or 0)
        entry = cache.get(out_path)
        up_to_date = (entry is not None and entry.get('sig') == sig
                      and entry.get('hex') == hexcol
                      and int(entry.get('floor') or 0) == floor
                      and os.path.exists(out_path))
        if up_to_date and not args.force:
            continue
        w, h, rgba = read_png_rgba(texture)
        rendered = render_output(rgba, hex_to_rgb(hexcol), False, None, floor)
        os.makedirs(os.path.dirname(out_path) or '.', exist_ok=True)
        write_png_rgba(out_path, w, h, rendered)
        cache[out_path] = {'sig': sig, 'hex': hexcol, 'floor': floor}
        cache_dirty = True
        print(out_path)

    if cache_dirty:
        os.makedirs(os.path.dirname(CACHE_PATH) or '.', exist_ok=True)
        tmp = CACHE_PATH + '.tmp'
        with open(tmp, 'w', encoding='utf-8') as f:
            json.dump(cache, f, indent=2, sort_keys=True)
        os.replace(tmp, CACHE_PATH)


if __name__ == '__main__':
    main()
