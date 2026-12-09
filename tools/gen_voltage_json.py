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


def is_generated(entry):
    for key in ("tex", "texTop", "texSide", "texFront", "texBottom"):
        tex = entry.get(key, "")
        if (isinstance(tex, str) and tex.startswith("assets/block/casings/")
                and "_machine_casing_" in tex):
            return True
    return False


def signature(tiers, tex_dir):
    h = hashlib.sha256()
    h.update(json.dumps(tiers).encode("utf-8"))
    h.update(b"\0")
    for tier in tiers:
        for part, path in casing_paths(tex_dir, tier).items():
            h.update(part.encode("utf-8"))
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
    ap.add_argument("--blocks-out", default=os.path.join(root, "assets", "blocks.json"))
    ap.add_argument("--cache", default=os.path.join(root, "core", ".gen_voltage_cache.json"))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    tiers = load_tiers(args.csv)
    sig = signature(tiers, args.tex_dir)
    if not args.force and os.path.exists(args.blocks_out) and os.path.exists(args.cache):
        try:
            with open(args.cache, encoding="utf-8") as f:
                if json.load(f).get("sig") == sig:
                    print(f"skip {args.blocks_out}")
                    return
        except Exception:
            pass

    generated = build_blocks(tiers, args.tex_dir, root)
    gen_names = {b["name"] for b in generated}
    entries = []
    if os.path.exists(args.blocks_out):
        with open(args.blocks_out, encoding="utf-8") as f:
            data = json.load(f)
        existing = data.get("blocks", []) if isinstance(data, dict) else data
        for entry in existing:
            if entry.get("name") in gen_names or is_generated(entry):
                continue
            entries.append(entry)
    entries.extend(generated)

    os.makedirs(os.path.dirname(args.blocks_out) or ".", exist_ok=True)
    tmp = args.blocks_out + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"blocks": entries}, f, indent=2)
        f.write("\n")
    os.replace(tmp, args.blocks_out)
    with open(args.cache, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"sig": sig, "count": len(generated)}, f, indent=2)
        f.write("\n")
    print(args.blocks_out)


if __name__ == "__main__":
    main()
