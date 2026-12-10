#!/usr/bin/env python3
import argparse
import hashlib
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import cache_is_fresh, project_root, write_cache, write_json
from gen_ores_json import color_display, form_display
from material_csv import offset_tier, get, load_rows, optional, parse_weighted

TIER_YIELD = [1.0, 1.2, 1.4, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 8.0, 10.0, 12.0, 16.0, 20.0, 24.0, 32.0]

CONFIG = {
    "machine": "ore_mill",
    "mode": 1,
    "byproduct_form": "dust",
    "fluid_mb": 100,
    "fluid_tier_mult": 1,
    "fluid_min_tier": 1,
    "fluid_out_mb": 100,
    "energy_mult": 1,
}

CRUSH_STAGES = (
    ("raw_ore", "crushed"),
    ("crushed", "crushed_purified"),
    ("crushed_purified", "crushed_refined"),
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


def byproduct_name(token):
    if token.endswith("_dust"):
        return color_display(token)
    return form_display(CONFIG["byproduct_form"], token)


def crush_fluid_amount(tier_index):
    tier = max(tier_index, CONFIG["fluid_min_tier"])
    return CONFIG["fluid_mb"] * tier * CONFIG["fluid_tier_mult"]


def crush_output_fluid_amount(tier_index):
    tier = max(tier_index, CONFIG["fluid_min_tier"])
    return CONFIG["fluid_out_mb"] * tier * CONFIG["fluid_tier_mult"]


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
    ap.add_argument("--out", default=os.path.join(root, "assets", "gen_ore_processing.json"))
    ap.add_argument("--cache", default=os.path.join(root, "core", ".gen_ore_processing_cache.json"))
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    sig = signature(args.csv, args.voltage_csv)
    if not args.force and cache_is_fresh(args.cache, sig):
        print(f"skip {args.out}")
        return

    tier_indices, tier_eus = load_voltage_data(args.voltage_csv)
    rows = load_rows(args.csv)
    recipes = []
    for row in rows:
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        stage_tier = offset_tier(tier_index, 0, list(tier_indices))
        eu_per_tick = tier_eus.get(stage_tier, 2) * CONFIG["energy_mult"]
        ymult = TIER_YIELD[min(tier_index, len(TIER_YIELD) - 1)]
        fluid = optional(get(row, "crush_fluid"))
        fluid_out = optional(get(row, "crush_output_fluid"))
        chanced = parse_weighted(optional(get(row, "crush_chanced_outputs")))

        for stage_index, (in_form, out_form) in enumerate(CRUSH_STAGES):
            inputs = [{"item": form_display(in_form, color), "count": 1}]
            if fluid:
                inputs.append({"fluid": fluid,
                               "amount": crush_fluid_amount(tier_index)})
            outputs = [{"item": form_display(out_form, color), "count": 1}]
            if fluid_out:
                outputs.append({"fluid": fluid_out,
                                "amount": crush_output_fluid_amount(tier_index)})
            for j, (name, chance) in enumerate(chanced):
                if j % len(CRUSH_STAGES) != stage_index:
                    continue
                chance_int = int(max(0, min(100, round(chance * ymult))))
                outputs.append({"item": byproduct_name(name),
                                "count": 1, "chance": chance_int})
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:crush{stage_index + 1}",
                "machine": CONFIG["machine"],
                "mode": CONFIG["mode"],
                "shaped": False,
                "inputs": inputs,
                "outputs": outputs,
                "energy": {"type": "eu", "euPerTick": eu_per_tick,
                           "minTier": stage_tier},
            })

    write_json(args.out, {"recipes": recipes})
    write_cache(args.cache, {"sig": sig, "count": len(recipes)})
    print(f"{args.out} ({len(recipes)} recipes)")


if __name__ == "__main__":
    main()
