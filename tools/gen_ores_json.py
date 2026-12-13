#!/usr/bin/env python3
import argparse

from common import cache_is_fresh, write_cache
from material_names import (FORM_NAMES, color_display, form_display,
                            load_colors, load_crystal_flags,
                            load_leach_flags, load_material_tiers,
                            load_ore_flags)
import hashlib
import json
import os








NO_ORE_EXCLUDED_FORMS = {
    "concentrated", "crushed", "crushed_purified", "crushed_refined",
    "dust_impure", "dust_pure", "powder", "raw_ore", "shard", "sludge",
}


def form_key_from_base(filename):
    stem, ext = os.path.splitext(filename)
    if ext.lower() != ".png" or not stem.endswith("_base"):
        return None
    return stem[:-5]



def collect_bases(dirpath):
    bases = []
    for name in sorted(os.listdir(dirpath)):
        fk = form_key_from_base(name)
        if fk is not None:
            bases.append((fk, name))
    return bases


def load_part_materials(path):
    if not path or not os.path.exists(path):
        return {}
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    return {str(k): {str(m) for m in v} for k, v in data.items()}


def build_items(colors, dir_bases, project_root, tag_prefix="ore", name_style="color_form", ore_flags=None, tiers=None, leach_flags=None, crystal_flags=None, part_materials=None):
    items = []
    for ores_dir, bases in dir_bases:
        ores_dir_abs = os.path.abspath(ores_dir)
        for color in colors:
            for form_key, base_file in bases:
                if ore_flags is not None and color not in ore_flags and form_key in NO_ORE_EXCLUDED_FORMS:
                    continue
                if leach_flags is not None and color in leach_flags and form_key == "concentrated":
                    continue
                if crystal_flags is not None and form_key == "crystal" and color not in crystal_flags:
                    continue
                if part_materials is not None and form_key in part_materials and color not in part_materials[form_key]:
                    continue
                display = form_display(form_key, color)
                icon_name = f"{color}_{form_key}.png" if name_style == "color_form" else base_file.replace("_base", f"_{color}")
                icon_abs = os.path.join(ores_dir_abs, icon_name)
                icon = os.path.relpath(icon_abs, project_root).replace("\\", "/")
                tags = f"{form_key},voltage_form:{form_key}"
                entry = {
                    "name": display,
                    "displayName": display,
                    "icon": icon,
                    "maxStack": 64,
                    "type": "material",
                    "tags": tags,
                }
                if tiers and color in tiers:
                    entry["tier"] = tiers[color]
                items.append(entry)
    return items


def inputs_signature(colors, dir_bases):
    h = hashlib.sha256()
    h.update(json.dumps(colors, sort_keys=True).encode("utf-8"))
    h.update(b"\0")
    for dirpath, bases in dir_bases:
        for form_key, fn in bases:
            p = os.path.join(dirpath, fn)
            st = os.stat(p)
            h.update(dirpath.encode("utf-8"))
            h.update(fn.encode("utf-8"))
            h.update(str(st.st_mtime_ns if hasattr(st, "st_mtime_ns") else int(st.st_mtime)).encode("utf-8"))
            h.update(str(st.st_size).encode("utf-8"))
            h.update(b"\0")
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "material_data.json")))
    ap.add_argument("--part-materials", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "part_materials.json")))
    ap.add_argument("--ores-dir", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "item", "ores")))
    ap.add_argument("--out", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "ores.json")))
    ap.add_argument("--cache", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", ".gen_ores_cache.json")))
    ap.add_argument("--tag", default="ore")
    ap.add_argument("--name-style", choices=["color_form", "form_color"], default="color_form")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--only-tier-materials", action="store_true")
    ap.add_argument("--voltage-data", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "voltage_data.json")))
    ap.add_argument("--gen-blocks", action="store_true", help="Also (re)generate ore block entries in --blocks-out from --block-ores-dir textures")
    ap.add_argument("--blocks-out", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "blocks.json")))
    ap.add_argument("--block-ores-dir", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "block", "ores")))
    args = ap.parse_args()

    colors = load_colors(args.data)
    if args.only_tier_materials:
        with open(args.voltage_data, encoding="utf-8") as f:
            vrows = json.load(f)
        if isinstance(vrows, dict):
            vrows = vrows.get("tiers", [])
        allowed = {r.get("ingotMaterial") for r in vrows if r.get("ingotMaterial")}
        colors = [c for c in colors if c in allowed]
    ore_flags = load_ore_flags(args.data)
    leach_flags = load_leach_flags(args.data)
    crystal_flags = load_crystal_flags(args.data)
    part_materials = load_part_materials(args.part_materials)
    tiers = load_material_tiers(args.data)
    dir_bases = []
    if os.path.isdir(args.ores_dir):
        dir_bases.append((args.ores_dir, collect_bases(args.ores_dir)))
    color_set = set(colors)

    removed = 0
    for dirpath, bases in dir_bases:
        valid_forms = {fk for fk, _ in bases}
        for name in os.listdir(dirpath):
            if not name.lower().endswith(".png"):
                continue
            if form_key_from_base(name):
                continue
            stem, _ = os.path.splitext(name)
            matched_form = None
            matched_color = None
            for color in sorted(color_set, key=len, reverse=True):
                suffix = f"_{color}"
                prefix = f"{color}_"
                if stem.endswith(suffix):
                    matched_form = stem[: -len(suffix)]
                    matched_color = color
                    break
                if stem.startswith(prefix):
                    matched_form = stem[len(prefix):]
                    matched_color = color
                    break
            excluded = (
                matched_color is not None
                and ((matched_form in NO_ORE_EXCLUDED_FORMS
                      and matched_color not in ore_flags)
                     or (matched_form == "crystal"
                         and matched_color not in crystal_flags)
                     or (matched_form in part_materials
                         and matched_color not in part_materials[matched_form]))
            )
            if matched_form and (matched_form not in valid_forms or excluded):
                os.remove(os.path.join(dirpath, name))
                removed += 1
                print(f"removed {os.path.join(dirpath, name)}")
    if removed:
        print(f"removed {removed} orphan pngs")

    project_root = os.path.normpath(os.path.join(os.path.dirname(__file__), ".."))
    if args.gen_blocks:
        ore_flags = load_ore_flags(args.data)
        generated = []
        for color in colors:
            if color not in ore_flags:
                continue
            tex_abs = os.path.join(args.block_ores_dir, f"{color}_ore.png")
            if not os.path.exists(tex_abs):
                continue
            tex = os.path.relpath(tex_abs, project_root).replace("\\", "/")
            disp = color_display(color)
            generated.append({
                "name": f"{disp} Ore",
                "tex": tex,
                "solid": True,
                "hardness": 3.0,
                "dropItem": f"Raw {disp} Ore",
            })
        gen_names = {b["name"] for b in generated}
        entries = []
        if os.path.exists(args.blocks_out):
            try:
                data = json.load(open(args.blocks_out, encoding="utf-8"))
                existing = data.get("blocks", []) if isinstance(data, dict) else data
                for e in existing:
                    if e.get("name") in gen_names:
                        continue
                    texs = [e.get(k, "") for k in ("tex", "texTop", "texSide", "texFront", "texBottom")]
                    if any(isinstance(t, str) and t.startswith("assets/block/ores/") for t in texs):
                        continue
                    entries.append(e)
            except Exception:
                entries = []
        for color in colors:
            tex_abs = os.path.join(args.block_ores_dir, f"{color}_block.png")
            if not os.path.exists(tex_abs):
                continue
            tex = os.path.relpath(tex_abs, project_root).replace("\\", "/")
            disp = color_display(color)
            generated.append({
                "name": f"{disp} Block",
                "tex": tex,
                "solid": True,
                "hardness": 3.0,
            })
        entries.extend(generated)
        os.makedirs(os.path.dirname(args.blocks_out) or ".", exist_ok=True)
        tmp = args.blocks_out + ".tmp"
        with open(tmp, "w", encoding="utf-8", newline="\n") as f:
            json.dump({"blocks": entries}, f, indent=2)
            f.write("\n")
        os.replace(tmp, args.blocks_out)
        print(args.blocks_out)

    sig = inputs_signature(colors, dir_bases) + "|" + args.tag + "|" + args.name_style + ("|blocks3" if args.gen_blocks else "") + "|noore1" + "|" + json.dumps(tiers, sort_keys=True) + "|" + json.dumps(sorted(leach_flags)) + "|" + json.dumps(sorted(crystal_flags)) + "|" + json.dumps({k: sorted(v) for k, v in part_materials.items()}, sort_keys=True)

    if (not args.force and os.path.exists(args.out)
            and cache_is_fresh(args.cache, sig)):
        print(f"skip {args.out}")
        return

    project_root = os.path.normpath(os.path.join(os.path.dirname(__file__), ".."))
    items = build_items(colors, dir_bases, project_root, tag_prefix=args.tag, name_style=args.name_style, ore_flags=ore_flags, tiers=tiers, leach_flags=leach_flags, crystal_flags=crystal_flags, part_materials=part_materials)
    if args.gen_blocks:
        for color in colors:
            if color not in ore_flags:
                continue
            tex_abs = os.path.join(args.block_ores_dir, f"{color}_ore.png")
            if not os.path.exists(tex_abs):
                continue
            tex = os.path.relpath(tex_abs, project_root).replace("\\", "/")
            disp = color_display(color)
            oreEntry = {
                "name": f"{disp} Ore",
                "displayName": f"{disp} Ore",
                "icon": tex,
                "maxStack": 64,
                "type": "block",
                "block": f"{disp} Ore",
            }
            if color in tiers:
                oreEntry["tier"] = tiers[color]
            items.append(oreEntry)
        for color in colors:
            tex_abs = os.path.join(args.block_ores_dir, f"{color}_block.png")
            if not os.path.exists(tex_abs):
                continue
            tex = os.path.relpath(tex_abs, project_root).replace("\\", "/")
            disp = color_display(color)
            blockEntry = {
                "name": f"{disp} Block",
                "displayName": f"{disp} Block",
                "icon": tex,
                "maxStack": 64,
                "type": "block",
                "block": f"{disp} Block",
            }
            if color in tiers:
                blockEntry["tier"] = tiers[color]
            items.append(blockEntry)
    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    tmp = args.out + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"items": items}, f, indent=2)
        f.write("\n")
    os.replace(tmp, args.out)

    write_cache(args.cache, {"sig": sig, "count": len(items)})
    print(args.out)


if __name__ == "__main__":
    main()
