#!/usr/bin/env python3
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root
from material_names import form_display
from material_csv import get, load_rows, optional
from ore_recipes import energy, fluid_amount, run_generator, stage_tier, stage_yield

CONFIG = {
    "machine": "roaster",
    "oxygen_mb": 500,
    "fluid_tier_mult": 1,
    "fluid_min_tier": 1,
    "energy_mult": 1,
}

ROAST_METHODS = ("flotation",)
SOLUTION_METHODS = ("leach",)


def build(args, tier_names, tier_indices, tier_eus, offsets):
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        method = optional(get(row, "concentration"))
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        if method in SOLUTION_METHODS:
            tier = stage_tier(tier_name, CONFIG["machine"], tier_names, offsets)
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:calcine",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": form_display("crystal", color), "count": 1}],
                "outputs": [{"item": form_display("dust_impure", color), "count": 1}],
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            })
            continue
        if method in ROAST_METHODS:
            tier = stage_tier(tier_name, CONFIG["machine"], tier_names, offsets)
            gas = fluid_amount(CONFIG["oxygen_mb"], tier_index,
                               CONFIG["fluid_min_tier"],
                               CONFIG["fluid_tier_mult"])
            so2 = gas * 2 // 3
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:roast",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": form_display("concentrated", color), "count": 1},
                           {"fluid": "oxygen", "amount": gas}],
                "outputs": [{"item": form_display("dust_impure", color),
                             "count": stage_yield(tier_index, 1.5)},
                            {"fluid": "sulfur_dioxide", "amount": so2}],
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            })
        else:
            tier = stage_tier(tier_name, "reduction_furnace", tier_names, offsets)
            recipes.append({
                "id": f"gen:reduction_furnace:{color}:reduce",
                "machine": "reduction_furnace",
                "shaped": False,
                "inputs": [{"item": form_display("concentrated", color), "count": 1},
                           {"item": form_display("dust", "carbon"), "count": 1}],
                "outputs": [{"item": form_display("dust_impure", color),
                             "count": stage_yield(tier_index, 1.5)},
                            {"item": "Slag Dust", "count": 1}],
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            })
    return recipes


def main():
    root = project_root()
    run_generator(
        CONFIG,
        os.path.join(root, "assets", "gen_roast_recipes.json"),
        os.path.join(root, "core", ".gen_roast_cache.json"),
        __file__,
        build,
    )


if __name__ == "__main__":
    main()
