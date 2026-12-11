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

PURIFY_WASTE = {
    "sulfuric_acid": "acid_tailings",
    "hydrochloric_acid": "acid_tailings",
    "hydrogen_fluoride": "acid_tailings",
    "hydrogen_cyanide": "barren_cyanide_solution",
    "cyanide_solution": "barren_cyanide_solution",
    "ammonium_chloride": "tailings",
    "titanium_tetrachloride": "tailings",
    "zirconium_tetrachloride": "tailings",
    "water": "spent_brine",
}

PRECIPITANT_WASTE = {
    "sodium_carbonate": "spent_brine",
    "ammonia": "spent_lye",
}


def build(args, tier_names, tier_indices, tier_eus, offsets):
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        process = optional(get(row, "process"))
        purify = optional(get(row, "purify_fluid"))
        precipitant = optional(get(row, "precipitant"))
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        ymult = stage_yield(tier_index, 1.5)

        tier = stage_tier(tier_name, "purifier", tier_names, offsets)
        skip_purifier = process in (
            "kroll", "coal_coke", "mercury_roast", "blast", "crystallize", "dissolve",
            "zinc_leach", "copper_smelting", "moly_roast", "aluminum_bayer", "lithium_brine",
            "gold_cyanide", "silver_cyanide", "pgm_separation", "gem_cut", "graphite_purify",
            "redstone_roast")
        if not skip_purifier:
            purifier = {
                "id": f"gen:purifier:{color}:pure",
                "machine": "purifier",
                "shaped": False,
                "inputs": [{"item": form_display("dust_impure", color), "count": 1}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult}],
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            }
            if purify:
                purifier["inputs"].append({"fluid": purify, "amount": 1000})
                purifier["outputs"].append(
                    {"fluid": PURIFY_WASTE.get(purify, "acid_tailings"),
                     "amount": 1000})
            recipes.append(purifier)

        solution = optional(get(row, "wash_output_fluid"))
        if process in ("aluminum_bayer",):
            amount = fluid_amount(CONFIG["fluid_mb"], tier_index,
                                  CONFIG["fluid_min_tier"],
                                  CONFIG["fluid_tier_mult"])
            tier = stage_tier(tier_name, "crystallizer", tier_names, offsets)
            recipes.append({
                "id": f"gen:crystallizer:{color}:crystal",
                "machine": "crystallizer",
                "shaped": False,
                "inputs": [{"fluid": solution, "amount": amount}],
                "outputs": [{"item": form_display("crystal", color), "count": ymult},
                            {"fluid": "red_mud", "amount": amount // 2}],
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            })
            continue
        if process in ("lithium_brine",):
            amount = fluid_amount(CONFIG["fluid_mb"], tier_index,
                                  CONFIG["fluid_min_tier"],
                                  CONFIG["fluid_tier_mult"])
            tier = stage_tier(tier_name, "chemical_reactor", tier_names, offsets)
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:carbonate",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"fluid": solution, "amount": amount},
                           {"fluid": "sodium_carbonate", "amount": amount // 2}],
                "outputs": [{"fluid": "lithium_chloride_solution", "amount": amount},
                            {"fluid": "spent_brine", "amount": amount // 2}],
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            })
            continue
        if process not in ("precipitate", "crystallize", "dissolve") or not solution:
            continue
        amount = fluid_amount(CONFIG["fluid_mb"], tier_index,
                              CONFIG["fluid_min_tier"],
                              CONFIG["fluid_tier_mult"])
        if precipitant:
            tier = stage_tier(tier_name, CONFIG["machine"], tier_names, offsets)
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:precipitation",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"fluid": solution, "amount": amount},
                           {"fluid": precipitant, "amount": amount // 2}],
                "outputs": [{"item": form_display("dust_impure", color),
                             "count": ymult},
                            {"fluid": PRECIPITANT_WASTE.get(precipitant,
                                                           "acid_tailings"),
                             "amount": amount}],
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            })
            continue
        tier = stage_tier(tier_name, "crystallizer", tier_names, offsets)
        if process == "dissolve":
            waste = "spent_brine"
            product = form_display("dust_pure", color)
            rid = f"gen:crystallizer:{color}:salt"
        else:
            waste = "spent_lye"
            product = form_display("crystal", color)
            rid = f"gen:crystallizer:{color}:crystal"
        recipes.append({
            "id": rid,
            "machine": "crystallizer",
            "shaped": False,
            "inputs": [{"fluid": solution, "amount": amount}],
            "outputs": [{"item": product, "count": ymult},
                        {"fluid": waste, "amount": amount}],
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
