#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import sys
import struct
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from material_data import load_rows
from material_names import load_flag_column


def read_png_rgba(path):
    with open(path, 'rb') as f:
        sig = f.read(8)
        if sig != b'\x89PNG\r\n\x1a\n':
            raise ValueError(f'not a png: {path}')
        w = h = bit_depth = color_type = interlace = None
        plte = None
        trns = None
        idat = bytearray()
        while True:
            hdr = f.read(8)
            if len(hdr) < 8:
                break
            length, ctype = struct.unpack('>I4s', hdr)
            data = f.read(length)
            f.read(4)
            if ctype == b'IHDR':
                w, h, bit_depth, color_type, _, _, interlace = struct.unpack('>IIBBBBB', data)
            elif ctype == b'PLTE':
                plte = data
            elif ctype == b'tRNS':
                trns = data
            elif ctype == b'IDAT':
                idat.extend(data)
            elif ctype == b'IEND':
                break
        if None in (w, h, bit_depth, color_type, interlace):
            raise ValueError(f'invalid png: {path}')
        if interlace != 0:
            raise ValueError(f'unsupported png format (need non-interlaced): {path}')
        if bit_depth == 8 and color_type in (0, 2, 4, 6):
            nch = {0: 1, 2: 3, 4: 2, 6: 4}[color_type]
            raw = zlib.decompress(bytes(idat))
            stride = w * nch
            out = bytearray(w * h * 4)
            i = 0
            prev = bytearray(stride)
            for y in range(h):
                filt = raw[i]
                i += 1
                row = bytearray(raw[i:i + stride])
                i += stride
                recon = bytearray(stride)
                for x in range(stride):
                    a = recon[x - nch] if x >= nch else 0
                    b = prev[x]
                    c = prev[x - nch] if x >= nch else 0
                    if filt == 0:
                        v = row[x]
                    elif filt == 1:
                        v = (row[x] + a) & 0xFF
                    elif filt == 2:
                        v = (row[x] + b) & 0xFF
                    elif filt == 3:
                        v = (row[x] + ((a + b) // 2)) & 0xFF
                    elif filt == 4:
                        p = a + b - c
                        pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                        pr = a if pa <= pb and pa <= pc else b if pb <= pc else c
                        v = (row[x] + pr) & 0xFF
                    else:
                        raise ValueError(f'unsupported filter {filt}')
                    recon[x] = v
                prev = recon
                for x in range(w):
                    si = x * nch
                    di = (y * w + x) * 4
                    if nch == 1:
                        out[di] = out[di + 1] = out[di + 2] = recon[si]
                        out[di + 3] = 255
                    elif nch == 2:
                        out[di] = out[di + 1] = out[di + 2] = recon[si]
                        out[di + 3] = recon[si + 1]
                    elif nch == 3:
                        out[di:di + 3] = recon[si:si + 3]
                        out[di + 3] = 255
                    else:
                        out[di:di + 4] = recon[si:si + 4]
            return w, h, bytes(out)
        if color_type == 3 and bit_depth in (1, 2, 4, 8) and plte is not None:
            palette = [(plte[i], plte[i + 1], plte[i + 2]) for i in range(0, len(plte), 3)]
            alpha = [255] * len(palette)
            if trns is not None:
                for i in range(min(len(trns), len(alpha))):
                    alpha[i] = trns[i]
            raw = zlib.decompress(bytes(idat))
            stride = (w * bit_depth + 7) // 8
            out = bytearray(w * h * 4)
            i = 0
            prev = bytearray(stride)
            for y in range(h):
                filt = raw[i]
                i += 1
                row = bytearray(raw[i:i + stride])
                i += stride
                recon = bytearray(stride)
                for x in range(stride):
                    a = recon[x - 1] if x >= 1 else 0
                    b = prev[x]
                    c = prev[x - 1] if x >= 1 else 0
                    if filt == 0:
                        v = row[x]
                    elif filt == 1:
                        v = (row[x] + a) & 0xFF
                    elif filt == 2:
                        v = (row[x] + b) & 0xFF
                    elif filt == 3:
                        v = (row[x] + ((a + b) // 2)) & 0xFF
                    elif filt == 4:
                        p = a + b - c
                        pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                        pr = a if pa <= pb and pa <= pc else b if pb <= pc else c
                        v = (row[x] + pr) & 0xFF
                    else:
                        raise ValueError(f'unsupported filter {filt}')
                    recon[x] = v
                prev = recon
                bitpos = 0
                for x in range(w):
                    shift = 8 - bit_depth - (bitpos % 8)
                    idx = (recon[bitpos // 8] >> shift) & ((1 << bit_depth) - 1)
                    bitpos += bit_depth
                    di = (y * w + x) * 4
                    if idx < len(palette):
                        r, g, b = palette[idx]
                        a = alpha[idx]
                    else:
                        r = g = b = 0
                        a = 255
                    out[di] = r
                    out[di + 1] = g
                    out[di + 2] = b
                    out[di + 3] = a
            return w, h, bytes(out)

    import subprocess, shutil
    if shutil.which('ffmpeg'):
        p = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-frames:v', '1', '-f', 'rawvideo', '-pix_fmt', 'rgba', '-'], capture_output=True)
        if p.returncode == 0 and len(p.stdout) == w * h * 4:
            return w, h, p.stdout
    raise ValueError(f'unsupported png format: {path} (bit_depth={bit_depth}, color_type={color_type})')


def write_png_rgba(path, w, h, rgba):
    def chunk(ctype, data=b''):
        return struct.pack('>I', len(data)) + ctype + data + struct.pack('>I', zlib.crc32(ctype + data) & 0xFFFFFFFF)

    raw = bytearray()
    stride = w * 4
    for y in range(h):
        raw.append(0)
        raw.extend(rgba[y * stride:(y + 1) * stride])
    png = bytearray(b'\x89PNG\r\n\x1a\n')
    ihdr = struct.pack('>IIBBBBB', w, h, 8, 6, 0, 0, 0)
    png.extend(chunk(b'IHDR', ihdr))
    png.extend(chunk(b'IDAT', zlib.compress(bytes(raw), 9)))
    png.extend(chunk(b'IEND'))
    with open(path, 'wb') as f:
        f.write(png)


def hex_to_rgb(hexcol):
    h = hexcol.strip().lstrip('#')
    if len(h) != 6:
        raise ValueError(f'bad hex color: {hexcol}')
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def apply_color(rgba, rgb, keep_gray=False, floor=0):
    tr, tg, tb = rgb
    floor = max(0, min(255, int(floor)))
    span = 255 - floor
    out = bytearray(rgba)
    for i in range(0, len(out), 4):
        r, g, b, a = out[i:i + 4]
        if a == 0:
            continue
        lum = (r * 30 + g * 59 + b * 11) // 100
        if keep_gray and max(r, g, b) - min(r, g, b) <= 8 and lum >= 80:
            continue
        if floor > 0:
            lum = floor + (lum * span) // 255
        out[i] = (lum * tr) // 255
        out[i + 1] = (lum * tg) // 255
        out[i + 2] = (lum * tb) // 255
        out[i + 3] = a
    return bytes(out)


def composite_over(fg, bg):
    out = bytearray(fg)
    for i in range(0, len(fg), 4):
        fa = fg[i + 3] / 255.0
        if fa >= 1.0:
            out[i + 3] = 255
            continue
        ba = bg[i + 3] / 255.0
        oa = fa + ba * (1.0 - fa)
        if oa <= 0.0:
            out[i] = out[i + 1] = out[i + 2] = out[i + 3] = 0
            continue
        for c in range(3):
            out[i + c] = int((fg[i + c] * fa + bg[i + c] * ba * (1.0 - fa)) / oa)
        out[i + 3] = int(oa * 255)
    return bytes(out)


def normalize_luminance(rgba):
    peak = 0
    for i in range(0, len(rgba), 4):
        if rgba[i + 3] == 0:
            continue
        lum = (rgba[i] * 30 + rgba[i + 1] * 59 + rgba[i + 2] * 11) // 100
        if lum > peak:
            peak = lum
    if peak == 0 or peak >= 255:
        return rgba
    scale = 255.0 / peak
    out = bytearray(rgba)
    for i in range(0, len(out), 4):
        if out[i + 3] == 0:
            continue
        for c in range(3):
            v = int(out[i + c] * scale)
            out[i + c] = 255 if v > 255 else v
    return bytes(out)


def render_output(rgba, rgb, keep_gray, under, floor=0):
    src = normalize_luminance(rgba) if rgb == (255, 255, 255) else rgba
    tinted = apply_color(src, rgb, keep_gray, floor)
    if under is not None:
        tinted = composite_over(tinted, under)
    return tinted


def load_colors(data_path):
    rows = []
    for row in load_rows(data_path):
        name = (row.get('name') or '').strip()
        hexcol = (row.get('hex') or row.get('color') or '').strip().lower()
        if not name or not hexcol:
            continue
        rows.append((name, hexcol, hex_to_rgb(hexcol)))
    if not rows:
        raise ValueError(f'no colors loaded from {data_path}')
    return rows


def load_flags(data_path, column):
    return load_flag_column(data_path, column)


def load_part_materials(path):
    if not path:
        return None
    with open(path, encoding='utf-8') as f:
        data = json.load(f)
    return {str(k): {str(m) for m in v} for k, v in data.items()}


def file_sig(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        while True:
            chunk = f.read(65536)
            if not chunk:
                break
            h.update(chunk)
    return [h.hexdigest()[:16]]


def png_matches(path, w, h, rgba):
    try:
        ow, oh, orgba = read_png_rgba(path)
    except Exception:
        return False
    return ow == w and oh == h and orgba == rgba


def main():
    ap = argparse.ArgumentParser(
        description='Apply material colors to base PNGs, generating one file per color.',
        usage='python3 tools/apply_colors.py <base.png> [base2.png ...] [--data core/material_data.json] [--out-dir DIR] [--override] [--prefix PREFIX] [--drop-stem] [--force]',
    )
    ap.add_argument('pngs', nargs='*', help='Input base PNG file(s)')
    ap.add_argument('--data', default=os.path.normpath(os.path.join(os.path.dirname(__file__), '..', 'core', 'material_data.json')), help='Material data JSON (default: core/material_data.json)')
    ap.add_argument('--out-dir', default=None, help='Output directory (default: same directory as each input PNG)')
    ap.add_argument('--override', action='store_true', help='Overwrite existing output PNGs instead of skipping')
    ap.add_argument('--force', action='store_true', help='Regenerate outputs even when cache indicates they are up to date')
    ap.add_argument('--name-template', default='{form}_{color}', help='Output name template with {color} and {form} placeholders (form = base stem without _base)')
    ap.add_argument('--strip-prefix', default='', help='Strip this prefix from the form part of the name')
    ap.add_argument('--lower-names', action='store_true', help='Lowercase the color name in the output name')
    ap.add_argument('--composite-under', default=None, help='Composite the tinted output over this PNG (same dimensions)')
    ap.add_argument('--variant-group', action='store_true', help='Treat all input PNGs as variants of one form; deterministically pick one variant per color (by name hash)')
    ap.add_argument('--require-flag', default=None, help='Only generate colors whose COLUMN value is truthy (yes/true/1), e.g. hasOre')
    ap.add_argument('--keep-gray', action='store_true', help='Leave bright near-grey pixels (stone) unchanged; only tint saturated or dark pixels')
    ap.add_argument('--exclude-forms-no-ore', default=None, help='Comma list of forms to skip for colors whose hasOre column is not yes')
    ap.add_argument('--part-materials', default=None, help='JSON file mapping form -> allowed material names; forms present in the file are only generated for those materials')
    ap.add_argument('--only-tier-materials', action='store_true', help='Only generate colors listed as ingotMaterial in voltage data')
    ap.add_argument('--voltage-data', default=os.path.normpath(os.path.join(os.path.dirname(__file__), '..', 'core', 'voltage_data.json')), help='Voltage data JSON for --only-tier-materials')
    args = ap.parse_args()

    if not args.pngs:
        ap.print_usage()
        raise SystemExit(2)

    colors = load_colors(args.data)
    if args.only_tier_materials:
        with open(args.voltage_data, encoding='utf-8') as f:
            vrows = json.load(f)
        if isinstance(vrows, dict):
            vrows = vrows.get('tiers', [])
        allowed = {r.get('ingotMaterial') for r in vrows if r.get('ingotMaterial')}
        colors = [c for c in colors if c[0] in allowed]
    under = None
    if args.composite_under:
        under = read_png_rgba(args.composite_under)
    if args.require_flag:
        flagged = load_flags(args.data, args.require_flag)
        colors = [c for c in colors if c[0] in flagged]
    part_materials = load_part_materials(args.part_materials)
    exclude_forms_no_ore = None
    ore_flags = None
    if args.exclude_forms_no_ore:
        exclude_forms_no_ore = {f.strip() for f in args.exclude_forms_no_ore.split(',') if f.strip()}
        ore_flags = load_flags(args.data, 'hasOre')
    root_dir = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
    cache_path = os.path.join(os.path.dirname(os.path.abspath(args.data)), '.gen_colors_cache.json')
    cache = {}
    if os.path.exists(cache_path):
        try:
            with open(cache_path, 'r', encoding='utf-8') as f:
                cache = json.load(f)
        except Exception:
            cache = {}

    cache_mode = 'keep-gray' if args.keep_gray else 'full'
    cache_dirty = False
    if args.variant_group:
        variants = []
        for png in sorted(args.pngs):
            w, h, rgba = read_png_rgba(png)
            variants.append((png, file_sig(png), w, h, rgba))
        out_dir = args.out_dir or (os.path.dirname(sorted(args.pngs)[0]) or '.')
        os.makedirs(out_dir, exist_ok=True)
        for name, hexcol, rgb in colors:
            if part_materials is not None:

                _idx = int.from_bytes(hashlib.sha256(name.encode('utf-8')).digest()[:8], 'big') % len(variants)
                _vstem = os.path.splitext(os.path.basename(variants[_idx][0]))[0]
                _vform = _vstem[:-5] if _vstem.endswith('_base') else _vstem
                if args.strip_prefix and _vform.startswith(args.strip_prefix):
                    _vform = _vform[len(args.strip_prefix):]
                if _vform in part_materials and name not in part_materials[_vform]:
                    continue
            idx = int.from_bytes(hashlib.sha256(name.encode('utf-8')).digest()[:8], 'big') % len(variants)
            _, base_sig, w, h, rgba = variants[idx]
            vstem = os.path.splitext(os.path.basename(variants[idx][0]))[0]
            vform = vstem[:-5] if vstem.endswith('_base') else vstem
            if args.strip_prefix and vform.startswith(args.strip_prefix):
                vform = vform[len(args.strip_prefix):]
            cname = name.lower() if args.lower_names else name
            out_name = args.name_template.format(color=cname, form=vform) + '.png'
            out_path = os.path.join(out_dir, out_name)
            cache_key = os.path.relpath(os.path.abspath(out_path), root_dir).replace('\\', '/')
            entry = cache.get(cache_key)
            up_to_date = (
                entry is not None
                and entry.get('hex') == hexcol
                and entry.get('base_sig') == base_sig
                and entry.get('mode', 'full') == cache_mode
                and os.path.exists(out_path)
            )
            if up_to_date and not args.force:
                continue
            if os.path.exists(out_path) and not args.override and not args.force:
                continue
            rendered = render_output(rgba, rgb, args.keep_gray, under[2] if under else None)
            if os.path.exists(out_path) and png_matches(out_path, w, h, rendered):
                cache[cache_key] = {'hex': hexcol, 'base_sig': base_sig, 'mode': cache_mode}
                cache_dirty = True
                continue
            write_png_rgba(out_path, w, h, rendered)
            cache[cache_key] = {'hex': hexcol, 'base_sig': base_sig, 'mode': cache_mode}
            cache_dirty = True
            print(out_path)
        if cache_dirty:
            tmp = cache_path + '.tmp'
            with open(tmp, 'w', encoding='utf-8') as f:
                json.dump(cache, f, indent=2, sort_keys=True)
            os.replace(tmp, cache_path)
        return
    for png in args.pngs:
        png_dir = os.path.dirname(png) or '.'
        out_dir = args.out_dir or png_dir
        os.makedirs(out_dir, exist_ok=True)

        base_sig = file_sig(png)
        w = h = rgba = None
        base = os.path.basename(png)
        stem, ext = os.path.splitext(base)
        ext = ext or '.png'

        form_key = stem[:-5] if stem.endswith('_base') else stem
        if args.strip_prefix and form_key.startswith(args.strip_prefix):
            form_key = form_key[len(args.strip_prefix):]
        seen_out = set()
        for name, hexcol, rgb in colors:
            if (part_materials is not None and form_key in part_materials
                    and name not in part_materials[form_key]):
                continue
            if (exclude_forms_no_ore is not None and ore_flags is not None
                    and form_key in exclude_forms_no_ore
                    and name not in ore_flags):
                continue
            cname = name.lower() if args.lower_names else name
            name_part = args.name_template.format(color=cname, form=form_key)
            out_name = f'{name_part}{ext}'
            out_path = os.path.join(out_dir, out_name)
            if out_path in seen_out:
                continue
            seen_out.add(out_path)
            cache_key = os.path.relpath(os.path.abspath(out_path), root_dir).replace('\\', '/')
            entry = cache.get(cache_key)
            up_to_date = (
                entry is not None
                and entry.get('hex') == hexcol
                and entry.get('base_sig') == base_sig
                and entry.get('mode', 'full') == cache_mode
                and os.path.exists(out_path)
            )
            if up_to_date and not args.force:
                continue
            if rgba is None:
                w, h, rgba = read_png_rgba(png)
            rendered = render_output(rgba, rgb, args.keep_gray, under[2] if under else None)
            if os.path.exists(out_path) and png_matches(out_path, w, h, rendered):
                cache[cache_key] = {'hex': hexcol, 'base_sig': base_sig, 'mode': cache_mode}
                cache_dirty = True
                continue
            if os.path.exists(out_path) and not args.override and not args.force:
                continue
            write_png_rgba(out_path, w, h, rendered)
            cache[cache_key] = {'hex': hexcol, 'base_sig': base_sig, 'mode': cache_mode}
            cache_dirty = True
            print(out_path)

    if cache_dirty:
        tmp = cache_path + '.tmp'
        with open(tmp, 'w', encoding='utf-8') as f:
            json.dump(cache, f, indent=2, sort_keys=True)
        os.replace(tmp, cache_path)


if __name__ == '__main__':
    main()



