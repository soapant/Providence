#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import cache_is_fresh, project_root, write_cache, write_json
from gen_ores_json import form_display
from material_csv import offset_tier, get, load_rows, optional

TIER_YIELD = [1.0, 1.2, 1.4, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 8.0, 10.0, 12.0, 16.0, 20.0, 24.0, 32.0]


def stage_yield(tier_index, divisor):
    y = TIER_YIELD[min(tier_index, len(TIER_YIELD) - 1)]
    return max(1, int(y / divisor + 0.5))


CONFIG = {
    "smelter": "smelter",
    "casting": "casting_machine",
    "molten_mb": 1000,
    "energy_mult": 1,
}

CAST_FORMS = (
    ("ingot", "Ingot Casting Mold"),
    ("plate", "Plate Casting Mold"),
    ("rod", "Rod Casting Mold"),
)


def load_voltage_data(path):
    indices = {}
    eus = {}
    for i, row in enumerate(load_rows(path)):
        name = get(row, "name")
        if not name:
            continue
        indices[name] = i
        eus[name] = int(float(optional(get(row, "eu_per_tick")) or 0))
    return indices, eus


def signature(csv_path, voltage_csv):
    h = hashlib.sha256()
    for path in (csv_path, voltage_csv, os.path.abspath(__file__)):
        with open(path, "rb") as f:
            h.update(f.read())
        h.update(b"\0")
    h.update(json.dumps(CONFIG, sort_keys=True).encode("utf-8"))
    return h.hexdigest()


def main():
    root = project_root()
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv", default=os.path.join(root, "core", "material_data.csv"))
    ap.add_argument("--voltage-csv", default=os.path.join(root, "core", "voltage_data.csv"))
    ap.add_argument("--out", default=os.path.join(root, "assets", "gen_metal_recipes.json"))
    ap.add_argument("--cache", default=os.path.join(root, "core", ".gen_metal_cache.json"))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    sig = signature(args.csv, args.voltage_csv)
    if not args.force and cache_is_fresh(args.cache, sig):
        print(f"skip {args.out}")
        return

    tier_indices, tier_eus = load_voltage_data(args.voltage_csv)
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        stage_tier = offset_tier(tier_index, 2, list(tier_indices))
        eu_per_tick = tier_eus.get(stage_tier, 2) * CONFIG["energy_mult"]
        molten = f"molten_{color}"
        cast_count = stage_yield(tier_index, 2.0)
        energy = {"type": "eu", "euPerTick": eu_per_tick, "minTier": stage_tier}
        recipes.append({
            "id": f"gen:{CONFIG['smelter']}:{color}:melt",
            "machine": CONFIG["smelter"],
            "shaped": False,
            "inputs": [{"item": form_display("dust_pure", color), "count": 1}],
            "outputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]}],
            "energy": energy,
        })
        for form, mold in CAST_FORMS:
            recipes.append({
                "id": f"gen:{CONFIG['casting']}:{color}:{form}",
                "machine": CONFIG["casting"],
                "shaped": False,
                "inputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                           {"item": mold, "count": 1}],
                "outputs": [{"item": form_display(form, color), "count": cast_count}],
                "energy": energy,
            })

    write_json(args.out, {"recipes": recipes})
    write_cache(args.cache, {"sig": sig, "count": len(recipes)})
    print(f"{args.out} ({len(recipes)} recipes)")


if __name__ == "__main__":
    main()
