#!/usr/bin/env python3
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root
from material_names import form_display
from material_csv import get, load_rows, optional
from ore_recipes import (energy, fluid_amount, run_generator, stage_tier,
                         stage_yield)

CONFIG = {
    "machine": "ore_washer",
    "fluid_mb": 500,
    "fluid_tier_mult": 1,
    "fluid_min_tier": 1,
    "fluid_out_mb": 500,
    "energy_mult": 1,
}

DRY_METHODS = ("sorting",)
SOLUTION_METHODS = ("leach",)


def build(args, tier_names, tier_indices, tier_eus, offsets):
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        method = optional(get(row, "concentration"))
        if not method:
            continue
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        stage_tier_name = stage_tier(tier_name, CONFIG["machine"], tier_names,
                                     offsets)
        eu_per_tick = tier_eus.get(stage_tier_name, 2) * CONFIG["energy_mult"]
        ymult = stage_yield(tier_index, 3.0)
        fluid = optional(get(row, "wash_fluid"))
        fluid_out = optional(get(row, "wash_output_fluid"))

        inputs = [{"item": form_display("crushed_refined", color), "count": 1}]
        if fluid and method not in DRY_METHODS:
            inputs.append({"fluid": fluid,
                           "amount": fluid_amount(CONFIG["fluid_mb"],
                                                  tier_index,
                                                  CONFIG["fluid_min_tier"],
                                                  CONFIG["fluid_tier_mult"])})
        outputs = []
        if method not in SOLUTION_METHODS:
            outputs.append({"item": form_display("concentrated", color),
                            "count": max(1, int(round(ymult)))})
        outputs.append({"item": form_display("sludge", color), "count": 1})
        if fluid_out and method not in DRY_METHODS:
            amount = fluid_amount(CONFIG["fluid_out_mb"], tier_index,
                                  CONFIG["fluid_min_tier"],
                                  CONFIG["fluid_tier_mult"])
            if method in SOLUTION_METHODS:
                amount *= stage_yield(tier_index, 3.0)
            outputs.append({"fluid": fluid_out, "amount": amount})
        if not outputs:
            continue
        recipes.append({
            "id": f"gen:{CONFIG['machine']}:{color}:concentration",
            "machine": CONFIG["machine"],
            "shaped": False,
            "inputs": inputs,
            "outputs": outputs,
            "energy": energy(stage_tier_name, tier_eus, CONFIG["energy_mult"]),
        })

        press_tier = stage_tier(tier_name, "filter_press", tier_names, offsets)
        recipes.append({
            "id": f"gen:filter_press:{color}:sludge",
            "machine": "filter_press",
            "shaped": False,
            "inputs": [{"item": form_display("sludge", color), "count": 1}],
            "outputs": [{"fluid": "slurry", "amount": CONFIG["fluid_out_mb"]}],
            "energy": energy(press_tier, tier_eus, CONFIG["energy_mult"]),
        })
    return recipes


def main():
    root = project_root()
    run_generator(
        CONFIG,
        os.path.join(root, "assets", "gen_washer_recipes.json"),
        os.path.join(root, "core", ".gen_washer_cache.json"),
        __file__,
        build,
    )


if __name__ == "__main__":
    main()
