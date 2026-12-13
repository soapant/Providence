#!/usr/bin/env python3
import argparse
import hashlib
import json
import os

from apply_colors import (apply_color, composite_over, hex_to_rgb,
                          read_png_rgba, write_png_rgba)
from common import cache_is_fresh, project_root, rel, write_cache, write_json

WHITE = (255, 255, 255)


def tier_index_map(voltage_rows):
    tiers = []
    for row in voltage_rows:
        name = (row.get("name") or "").strip()
        if name:
            tiers.append(name)
    return {name: i for i, name in enumerate(tiers)}


TOOL_FACTORS = {
    "hammer": 1.5,
    "wrench": 1.3,
    "saw": 1.25,
    "mortar": 1.25,
    "knife": 1.1,
    "file": 0.8,
    "wire_cutter": 0.65,
}


def tool_durability(material, tier_index, tool_file):
    tier = tier_index.get(material.get("maxTier"), 0)
    try:
        time_value = float(material.get("timeValue") or 0)
    except (TypeError, ValueError):
        time_value = 0.0
    base = 80.0 + 60.0 * tier + 75.0 * time_value
    if material.get("hasOre") != "yes":
        base *= 1.6
    base *= TOOL_FACTORS.get(tool_file, 1.0)
    durability = int(round(base))
    return max(50, min(9999, durability))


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
            st = os.stat(path)
            h.update(str(int(st.st_mtime)).encode("utf-8"))
            h.update(str(st.st_size).encode("utf-8"))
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
    ap.add_argument("--out", default=os.path.join(root, "assets", "tools.json"))
    ap.add_argument("--cache", default=os.path.join(root, "core", ".gen_tools_cache.json"))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    with open(args.data, encoding="utf-8") as f:
        materials = json.load(f)
    with open(args.voltage_data, encoding="utf-8") as f:
        voltage_rows = json.load(f)
    with open(args.tools_data, encoding="utf-8") as f:
        tool_defs = json.load(f)["tools"]
    tier_index = tier_index_map(voltage_rows)

    layer_names = sorted({name for tool in tool_defs for name, _ in tool["layers"]})
    layer_paths = [os.path.join(args.layer_dir, f"{name}.png") for name in layer_names]
    sig = signature([args.data, args.voltage_data, args.tools_data] + layer_paths)
    if not args.force and os.path.exists(args.out) and cache_is_fresh(args.cache, sig):
        print(f"skip {args.out}")
        return

    layer_rgba = {}
    layer_size = None
    for name, path in zip(layer_names, layer_paths):
        w, h, rgba = read_png_rgba(path)
        layer_rgba[name] = rgba
        layer_size = (w, h)

    os.makedirs(args.tex_dir, exist_ok=True)
    items = []
    generated_files = set()
    for material in materials:
        mat_name = material.get("name") or ""
        display = material.get("displayName") or mat_name
        mat_rgb = hex_to_rgb(material.get("hex") or "#808080")
        for tool in tool_defs:
            durability = tool_durability(material, tier_index, tool["file"])
            layers = [(layer_rgba[name], bool(tinted)) for name, tinted in tool["layers"]]
            canvas = render_tool(layers, mat_rgb)
            file_name = f"{mat_name}_{tool['file']}.png"
            generated_files.add(file_name)
            out_path = os.path.join(args.tex_dir, file_name)
            write_png_rgba(out_path, layer_size[0], layer_size[1], canvas)
            items.append({
                "name": f"{display} {tool['name']}",
                "icon": rel(out_path, root),
                "maxStack": 1,
                "durability": durability,
                "type": "tool",
                "tags": f"tool:{tool['file']}",
                "displayName": f"{display} {tool['name']}",
            })

    for stale in os.listdir(args.tex_dir):
        if stale.endswith(".png") and stale not in generated_files:
            os.remove(os.path.join(args.tex_dir, stale))

    write_json(args.out, {"items": items})
    write_cache(args.cache, {"sig": sig, "items": len(items)})
    print(args.out)


if __name__ == "__main__":
    main()
