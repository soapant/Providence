#!/usr/bin/env python3
import argparse
import hashlib
import json
import os

from apply_colors import (apply_color, composite_over, hex_to_rgb,
                          read_png_rgba, write_png_rgba)
from common import cache_is_fresh, hash_file, project_root, write_cache

WHITE = (255, 255, 255)


def render_tool(layers_rgba, mat_rgb):
    canvas = None
    for rgba, tinted in layers_rgba:
        if tinted:
            layer = apply_color(rgba, mat_rgb)
        else:
            layer = apply_color(rgba, WHITE)
        if canvas is None:
            canvas = layer
        else:
            canvas = composite_over(layer, canvas)
    return canvas


def signature(paths):
    h = hashlib.sha256()
    for path in paths:
        h.update(path.encode("utf-8"))
        h.update(b"\0")
        if os.path.exists(path):
            hash_file(h, path)
        h.update(b"\0")
    return h.hexdigest()


def main():
    root = project_root()
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=os.path.join(root, "core", "material_data.json"))
    ap.add_argument("--voltage-data", default=os.path.join(root, "core", "voltage_data.json"))
    ap.add_argument("--tools-data", default=os.path.join(root, "core", "tools.json"))
    ap.add_argument("--layer-dir", default=os.path.join(root, "assets", "item", "tool_layers"))
    ap.add_argument("--tex-dir", default=os.path.join(root, "assets", "item", "tools"))
    ap.add_argument("--cache", default=os.path.join(root, "core", ".gen_tools_cache.json"))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    with open(args.data, encoding="utf-8") as f:
        materials = json.load(f)
    with open(args.tools_data, encoding="utf-8") as f:
        tool_defs = json.load(f)["tools"]

    layer_names = sorted({name for tool in tool_defs for name, _ in tool["layers"]})
    layer_paths = [os.path.join(args.layer_dir, f"{name}.png") for name in layer_names]
    sig = signature([args.data, args.voltage_data, args.tools_data] + layer_paths)
    if not args.force and cache_is_fresh(args.cache, sig):
        print(f"skip {args.tex_dir}")
        return

    layer_rgba = {}
    layer_size = None
    for name, path in zip(layer_names, layer_paths):
        w, h, rgba = read_png_rgba(path)
        layer_rgba[name] = rgba
        layer_size = (w, h)

    os.makedirs(args.tex_dir, exist_ok=True)
    generated_files = set()
    for material in materials:
        mat_name = material.get("name") or ""
        mat_rgb = hex_to_rgb(material.get("hex") or "#808080")
        for tool in tool_defs:
            layers = [(layer_rgba[name], bool(tinted)) for name, tinted in tool["layers"]]
            canvas = render_tool(layers, mat_rgb)
            file_name = f"{mat_name}_{tool['file']}.png"
            generated_files.add(file_name)
            out_path = os.path.join(args.tex_dir, file_name)
            write_png_rgba(out_path, layer_size[0], layer_size[1], canvas)

    for stale in os.listdir(args.tex_dir):
        if stale.endswith(".png") and stale not in generated_files:
            os.remove(os.path.join(args.tex_dir, stale))

    write_cache(args.cache, {"sig": sig, "items": len(generated_files)})
    print(args.tex_dir)


if __name__ == "__main__":
    main()
