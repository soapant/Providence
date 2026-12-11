#!/usr/bin/env python3
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root
from material_names import form_display
from material_csv import get, load_rows, optional
from ore_recipes import energy, fluid_amount, run_generator, stage_tier, stage_yield

CONFIG = {
    "machine": "precipitation_tank",
    "fluid_mb": 500,
    "fluid_tier_mult": 1,
    "fluid_min_tier": 1,
    "energy_mult": 1,
}


def build(args, tier_names, tier_indices, tier_eus, offsets):
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        ymult = stage_yield(tier_index, 1.5)

        tier = stage_tier(tier_name, "purifier", tier_names, offsets)
        recipes.append({
            "id": f"gen:purifier:{color}:pure",
            "machine": "purifier",
            "shaped": False,
            "inputs": [{"item": form_display("dust_impure", color), "count": 1},
                       {"fluid": "sulfuric_acid", "amount": 1000}],
            "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                        {"fluid": "acid_tailings", "amount": 1000}],
            "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
        })

        if optional(get(row, "concentration")) != "leach":
            continue
        solution = optional(get(row, "wash_output_fluid"))
        if not solution:
            continue
        amount = fluid_amount(CONFIG["fluid_mb"], tier_index,
                              CONFIG["fluid_min_tier"],
                              CONFIG["fluid_tier_mult"])
        tier = stage_tier(tier_name, CONFIG["machine"], tier_names, offsets)
        recipes.append({
            "id": f"gen:{CONFIG['machine']}:{color}:precipitation",
            "machine": CONFIG["machine"],
            "shaped": False,
            "inputs": [{"fluid": solution, "amount": amount},
                       {"fluid": "hydrogen_sulfide", "amount": amount // 2}],
            "outputs": [{"item": form_display("dust_impure", color), "count": ymult},
                        {"fluid": "acid_tailings", "amount": amount}],
            "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
        })
        tier = stage_tier(tier_name, "crystallizer", tier_names, offsets)
        recipes.append({
            "id": f"gen:crystallizer:{color}:crystal",
            "machine": "crystallizer",
            "shaped": False,
            "inputs": [{"fluid": solution, "amount": amount}],
            "outputs": [{"item": form_display("crystal", color), "count": ymult},
                        {"fluid": "acid_tailings", "amount": amount}],
            "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
        })
    return recipes


def main():
    root = project_root()
    run_generator(
        CONFIG,
        os.path.join(root, "assets", "gen_solution_recipes.json"),
        os.path.join(root, "core", ".gen_solution_cache.json"),
        __file__,
        build,
    )


if __name__ == "__main__":
    main()
