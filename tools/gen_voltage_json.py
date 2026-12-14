#!/usr/bin/env python3
import argparse
import hashlib
import json
import os

from common import (cache_is_fresh, project_root, read_json, rel, write_cache,
                    write_json)


def load_tiers(data_path):
    with open(data_path, encoding="utf-8") as f:
        rows = json.load(f)
    tiers = []
    for row in rows:
        name = (row.get("name") or "").strip()
        if name:
            tiers.append(name)
    return tiers


def casing_paths(tex_dir, tier):
    low = tier.lower()
    return {
        "top": os.path.join(tex_dir, f"{low}_machine_casing_top.png"),
        "side": os.path.join(tex_dir, f"{low}_machine_casing_side.png"),
        "bottom": os.path.join(tex_dir, f"{low}_machine_casing_bottom.png"),
    }


def build_blocks(tiers, tex_dir, root):
    blocks = []
    overlay_abs = os.path.join(root, "assets", "block", "hulls",
                               "overlay_energy_1a_out.png")
    overlay = rel(overlay_abs, root) if os.path.exists(overlay_abs) else None
    for tier in tiers:
        paths = casing_paths(tex_dir, tier)
        if not all(os.path.exists(p) for p in paths.values()):
            continue
        tex = {
            "texTop": rel(paths["top"], root),
            "texSide": rel(paths["side"], root),
            "texBottom": rel(paths["bottom"], root),
        }
        blocks.append({
            "name": f"{tier} Machine Casing",
            **tex,
            "solid": True,
            "hardness": 3.0,
        })
        hull = {
            "name": f"{tier} Machine Hull",
            **tex,
            "solid": True,
            "hardness": 3.0,
        }
        if overlay is not None:
            hull["overlayTex"] = overlay
        blocks.append(hull)
    return blocks


def form_title(stem):
    return " ".join(w.capitalize() for w in stem.split("_") if w)


PART_KEYS = {
    "electric_motor": "motor",
    "electric_piston": "piston",
    "electric_pump": "pump",
    "conveyor_module": "conveyor",
}


def build_items(tiers, item_dir, root):
    items = []
    if not os.path.isdir(item_dir):
        return items
    forms = []
    for fn in sorted(os.listdir(item_dir)):
        if fn.endswith("_base.png"):
            forms.append(fn[:-len("_base.png")])
    for tier in tiers:
        low = tier.lower()
        for form in forms:
            tex_name = f"{low}_{form}.png"
            tex_abs = os.path.join(item_dir, tex_name)
            if not os.path.exists(tex_abs):
                continue
            items.append({
                "name": f"{tier} {form_title(form)}",
                "displayName": f"{tier} {form_title(form)}",
                "icon": rel(tex_abs, root),
                "maxStack": 64,
                "type": "material",
                "tags": f"voltage,voltage_part:{PART_KEYS.get(form, form)}",
                "tier": tier,
            })
    return items


def is_generated_item(entry):
    icon = entry.get("icon", "")
    return isinstance(icon, str) and icon.startswith("assets/item/voltages/")


def is_generated_block(entry):
    for key in ("tex", "texTop", "texSide", "texFront", "texBottom"):
        tex = entry.get(key, "")
        if (isinstance(tex, str) and tex.startswith("assets/block/casings/")
                and "_machine_casing_" in tex):
            return True
    return False


def load_entries(path, key):
    data = read_json(path, {})
    return data.get(key, []) if isinstance(data, dict) else data


def write_entries(path, key, entries):
    entries = sorted(entries, key=lambda e: e.get("name", ""))
    write_json(path, {key: entries})


def _hash_file(h, path):
    try:
        with open(path, "rb") as f:
            while True:
                chunk = f.read(65536)
                if not chunk:
                    break
                h.update(chunk)
    except OSError:
        pass


def signature(tiers, tex_dir, item_dir=None):
    h = hashlib.sha256()
    h.update(json.dumps(tiers).encode("utf-8"))
    h.update(b"\0")
    if item_dir and os.path.isdir(item_dir):
        for fn in sorted(os.listdir(item_dir)):
            if fn.endswith(".png"):
                p = os.path.join(item_dir, fn)
                h.update(fn.encode("utf-8"))
                _hash_file(h, p)
                h.update(b"\0")
    for tier in tiers:
        for path in casing_paths(tex_dir, tier).values():
            h.update(path.encode("utf-8"))
            if os.path.exists(path):
                _hash_file(h, path)
            h.update(b"\0")
    return h.hexdigest()


def main():
    root = project_root()
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=os.path.join(root, "core", "voltage_data.json"))
    ap.add_argument("--tex-dir", default=os.path.join(root, "assets", "block", "casings"))
    ap.add_argument("--blocks-out", default=os.path.join(root, "assets", "blocks.json"))
    ap.add_argument("--item-dir", default=os.path.join(root, "assets", "item", "voltages"))
    ap.add_argument("--items-out", default=os.path.join(root, "assets", "voltages.json"))
    ap.add_argument("--cache", default=os.path.join(root, "core", ".gen_voltage_cache.json"))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    tiers = load_tiers(args.data)
    sig = signature(tiers, args.tex_dir, args.item_dir)
    if not args.force and cache_is_fresh(args.cache, sig):
        print(f"skip {args.blocks_out}")
        return

    generated_blocks = build_blocks(tiers, args.tex_dir, root)
    generated_items = build_items(tiers, args.item_dir, root)
    gen_item_names = {i["name"] for i in generated_items}
    items = [e for e in load_entries(args.items_out, "items")
             if e.get("name") not in gen_item_names and not is_generated_item(e)]
    items.extend(generated_items)
    write_entries(args.items_out, "items", items)
    gen_block_names = {b["name"] for b in generated_blocks}
    blocks = [e for e in load_entries(args.blocks_out, "blocks")
              if e.get("name") not in gen_block_names and not is_generated_block(e)]
    blocks.extend(generated_blocks)
    write_entries(args.blocks_out, "blocks", blocks)

    write_cache(args.cache, {"sig": sig, "blocks": len(generated_blocks), "items": len(generated_items)})
    print(args.blocks_out)


if __name__ == "__main__":
    main()
