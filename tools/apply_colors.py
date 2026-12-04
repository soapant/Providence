#!/usr/bin/env python3
import argparse
import csv
import os
import struct
import zlib


def read_png_rgba(path):
    with open(path, 'rb') as f:
        sig = f.read(8)
        if sig != b'\x89PNG\r\n\x1a\n':
            raise ValueError(f'not a png: {path}')
        w = h = bit_depth = color_type = interlace = None
        idat = bytearray()
        while True:
            hdr = f.read(8)
            if len(hdr) < 8:
                break
            length, ctype = struct.unpack('>I4s', hdr)
            data = f.read(length)
            f.read(4)  # crc
            if ctype == b'IHDR':
                w, h, bit_depth, color_type, _, _, interlace = struct.unpack('>IIBBBBB', data)
            elif ctype == b'IDAT':
                idat.extend(data)
            elif ctype == b'IEND':
                break
        if None in (w, h, bit_depth, color_type, interlace):
            raise ValueError(f'invalid png: {path}')
        if interlace != 0:
            raise ValueError(f'unsupported png format (need non-interlaced): {path}')
        if bit_depth == 8 and color_type in (2, 6):
            nch = 4 if color_type == 6 else 3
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
                    out[di:di + 3] = recon[si:si + 3]
                    out[di + 3] = recon[si + 3] if nch == 4 else 255
            return w, h, bytes(out)
    # Fallback for palette/grayscale/other formats: use ffmpeg if available.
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


def apply_color(rgba, rgb):
    tr, tg, tb = rgb
    out = bytearray(rgba)
    for i in range(0, len(out), 4):
        r, g, b, a = out[i:i + 4]
        if a == 0:
            continue
        lum = (r * 30 + g * 59 + b * 11) // 100
        out[i] = (lum * tr) // 255
        out[i + 1] = (lum * tg) // 255
        out[i + 2] = (lum * tb) // 255
        out[i + 3] = a
    return bytes(out)


def load_colors(csv_path):
    rows = []
    with open(csv_path, newline='') as f:
        r = csv.DictReader(f)
        for row in r:
            name = row.get('name') or row.get('Name')
            hexcol = row.get('hex') or row.get('Hex') or row.get('color')
            if not name or not hexcol:
                continue
            rows.append((name.strip(), hex_to_rgb(hexcol)))
    if not rows:
        raise ValueError(f'no colors loaded from {csv_path}')
    return rows


def main():
    ap = argparse.ArgumentParser(
        description='Apply molten color CSV to a base PNG, generating one file per color.',
        usage='python3 tools/apply_colors.py <base.png> [base2.png ...] [--csv core/colors.csv] [--out-dir DIR] [--override] [--prefix PREFIX] [--drop-stem]',
    )
    ap.add_argument('pngs', nargs='*', help='Input base PNG file(s)')
    ap.add_argument('--csv', default=os.path.normpath(os.path.join(os.path.dirname(__file__), '..', 'core', 'colors.csv')), help='Color CSV (default: core/colors.csv)')
    ap.add_argument('--out-dir', default=None, help='Output directory (default: same directory as each input PNG)')
    ap.add_argument('--override', action='store_true', help='Overwrite existing output PNGs instead of skipping')
    ap.add_argument('--prefix', default='', help='Prefix added before generated name part (e.g. --prefix molten_)')
    ap.add_argument('--drop-stem', action='store_true', help='When base is in stem, output <prefix><name><ext> instead of <prefix><stem-with-base-replaced><ext>')
    args = ap.parse_args()

    if not args.pngs:
        ap.print_usage()
        raise SystemExit(2)

    colors = load_colors(args.csv)
    for png in args.pngs:
        png_dir = os.path.dirname(png) or '.'
        out_dir = args.out_dir or png_dir
        os.makedirs(out_dir, exist_ok=True)

        w, h, rgba = read_png_rgba(png)
        base = os.path.basename(png)
        stem, ext = os.path.splitext(base)
        ext = ext or '.png'

        for name, rgb in colors:
            if 'base' in stem:
                name_part = name if args.drop_stem else stem.replace('base', name)
            else:
                name_part = f'{stem}_{name}'
            out_name = f'{args.prefix}{name_part}{ext}'
            out_path = os.path.join(out_dir, out_name)
            if os.path.exists(out_path) and not args.override:
                print(f'skip {out_path}')
                continue
            write_png_rgba(out_path, w, h, apply_color(rgba, rgb))
            print(out_path)


if __name__ == '__main__':
    main()
