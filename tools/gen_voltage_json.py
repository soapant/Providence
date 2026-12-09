#!/usr/bin/env python3
import argparse
import csv
import hashlib
import json
import os


def project_root():
    return os.path.normpath(
        os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))


def load_tiers(csv_path):
    tiers = []
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            name = (row.get("name") or "").strip()
            if name:
                tiers.append(name)
    return tiers


def rel(path, root):
    return os.path.relpath(os.path.abspath(path), root).replace("\\", "/")


def casing_paths(tex_dir, tier):
    low = tier.lower()
    return {
        "top": os.path.join(tex_dir, f"{low}_machine_casing_top.png"),
        "side": os.path.join(tex_dir, f"{low}_machine_casing_side.png"),
        "bottom": os.path.join(tex_dir, f"{low}_machine_casing_bottom.png"),
    }


def science_path(science_dir, tier):
    return os.path.join(science_dir, f"{tier.lower()}_science.png")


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


def build_science_items(tiers, science_dir, root):
    items = []
    for tier in tiers:
        path = science_path(science_dir, tier)
        if not os.path.exists(path):
            continue
        items.append({
            "name": f"{tier} Science",
            "displayName": f"{tier} Science",
            "icon": rel(path, root),
            "maxStack": 64,
            "type": "material",
            "tags": "science",
            "tier": tier,
        })
    return items


def is_generated_block(entry):
    for key in ("tex", "texTop", "texSide", "texFront", "texBottom"):
        tex = entry.get(key, "")
        if (isinstance(tex, str) and tex.startswith("assets/block/casings/")
                and "_machine_casing_" in tex):
            return True
    return False


def is_generated_item(entry):
    icon = entry.get("icon", "")
    return isinstance(icon, str) and icon.startswith("assets/item/sciences/")


def load_entries(path, key):
    if not os.path.exists(path):
        return []
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    return data.get(key, []) if isinstance(data, dict) else data


def write_entries(path, key, entries):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump({key: entries}, f, indent=2)
        f.write("\n")
    os.replace(tmp, path)


def signature(tiers, tex_dir, science_dir):
    h = hashlib.sha256()
    h.update(json.dumps(tiers).encode("utf-8"))
    h.update(b"\0")
    for tier in tiers:
        paths = list(casing_paths(tex_dir, tier).values())
        paths.append(science_path(science_dir, tier))
        for path in paths:
            h.update(path.encode("utf-8"))
            if os.path.exists(path):
                st = os.stat(path)
                h.update(str(int(st.st_mtime)).encode("utf-8"))
                h.update(str(st.st_size).encode("utf-8"))
            h.update(b"\0")
    return h.hexdigest()


def main():
    root = project_root()
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv", default=os.path.join(root, "core", "voltage_data.csv"))
    ap.add_argument("--tex-dir", default=os.path.join(root, "assets", "block", "casings"))
    ap.add_argument("--science-dir", default=os.path.join(root, "assets", "item", "sciences"))
    ap.add_argument("--blocks-out", default=os.path.join(root, "assets", "blocks.json"))
    ap.add_argument("--items-out", default=os.path.join(root, "assets", "sciences.json"))
    ap.add_argument("--cache", default=os.path.join(root, "core", ".gen_voltage_cache.json"))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    tiers = load_tiers(args.csv)
    sig = signature(tiers, args.tex_dir, args.science_dir)
    if not args.force and os.path.exists(args.cache):
        try:
            with open(args.cache, encoding="utf-8") as f:
                if json.load(f).get("sig") == sig:
                    print(f"skip {args.blocks_out}")
                    return
        except Exception:
            pass

    generated_blocks = build_blocks(tiers, args.tex_dir, root)
    gen_block_names = {b["name"] for b in generated_blocks}
    blocks = [e for e in load_entries(args.blocks_out, "blocks")
              if e.get("name") not in gen_block_names and not is_generated_block(e)]
    blocks.extend(generated_blocks)
    write_entries(args.blocks_out, "blocks", blocks)

    generated_items = build_science_items(tiers, args.science_dir, root)
    items = [e for e in load_entries(args.items_out, "items")
             if not is_generated_item(e)]
    items.extend(generated_items)
    write_entries(args.items_out, "items", items)

    with open(args.cache, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"sig": sig, "blocks": len(generated_blocks),
                   "items": len(generated_items)}, f, indent=2)
        f.write("\n")
    print(args.blocks_out)
    print(args.items_out)


if __name__ == "__main__":
    main()
