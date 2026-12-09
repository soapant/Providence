#!/usr/bin/env python3
import argparse
import csv
import hashlib
import json
import os


def load_rows(csv_path):
    rows = []
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            name = (row.get("name") or "").strip()
            if not name:
                continue
            rows.append({
                "name": name,
                "displayName": (row.get("displayName") or "").strip(),
                "tooltip": (row.get("tooltip") or "").strip(),
                "hex": (row.get("hex") or "").strip(),
            })
    return rows


def titleize(name):
    return " ".join(part.capitalize() for part in name.split("_") if part)


def load_material_tiers(csv_path):
    tiers = {}
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            name = (row.get("name") or "").strip()
            tier = (row.get("maxTier") or "").strip()
            if name and tier:
                tiers[name] = tier
    return tiers


def sig_for(paths, extra):
    h = hashlib.sha256()
    for p in paths:
        st = os.stat(p)
        h.update(os.path.basename(p).encode("utf-8"))
        h.update(str(st.st_mtime_ns if hasattr(st, "st_mtime_ns") else int(st.st_mtime)).encode("utf-8"))
        h.update(str(st.st_size).encode("utf-8"))
        h.update(b"\0")
    h.update(json.dumps(extra, sort_keys=True).encode("utf-8"))
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--fluids-csv", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "fluid_data.csv")))
    ap.add_argument("--materials-csv", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "material_data.csv")))
    ap.add_argument("--out", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "fluids.json")))
    ap.add_argument("--cache", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", ".gen_fluids_cache.json")))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    fluid_rows = load_rows(args.fluids_csv)
    material_rows = load_rows(args.materials_csv)
    material_tiers = load_material_tiers(args.materials_csv)

    extra = [
        {
            "name": "lava",
            "displayName": "Lava",
            "texture": "assets/block/lava_still.png",
        }
    ]
    sig = sig_for([args.fluids_csv, args.materials_csv], extra + [material_tiers])
    if not args.force and os.path.exists(args.out) and os.path.exists(args.cache):
        try:
            with open(args.cache, "r", encoding="utf-8") as f:
                cache = json.load(f)
            if cache.get("sig") == sig:
                print(f"skip {args.out}")
                return
        except Exception:
            pass

    fluids = []
    fluids.extend(extra)
    for r in fluid_rows:
        name = r["name"]
        fluids.append({
            "name": name,
            "displayName": r["displayName"] or titleize(name),
            "texture": f"assets/fluid/{name}.png",
            "tooltip": r["tooltip"],
        })
    for r in material_rows:
        name = r["name"]
        mat_display = r["displayName"] or titleize(name)
        entry = {
            "name": f"molten_{name}",
            "displayName": f"Molten {mat_display}",
            "texture": f"assets/fluid/molten_{name}.png",
            "tooltip": r.get("tooltip", ""),
        }
        if name in material_tiers:
            entry["tier"] = material_tiers[name]
        fluids.append(entry)

    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    tmp = args.out + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"fluids": fluids}, f, indent=2)
        f.write("\n")
    os.replace(tmp, args.out)

    os.makedirs(os.path.dirname(args.cache) or ".", exist_ok=True)
    with open(args.cache, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"sig": sig, "count": len(fluids)}, f, indent=2)
        f.write("\n")
    print(args.out)


if __name__ == "__main__":
    main()
