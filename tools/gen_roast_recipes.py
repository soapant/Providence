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


def tier_energy(tier_name, machine, tier_names, tier_eus, offsets):
    return energy(stage_tier(tier_name, machine, tier_names, offsets), tier_eus,
                  CONFIG["energy_mult"])


def build(args, tier_names, tier_indices, tier_eus, offsets):
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        process = optional(get(row, "process"))
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        ymult = stage_yield(tier_index, 1.5)
        gas = fluid_amount(CONFIG["oxygen_mb"], tier_index,
                           CONFIG["fluid_min_tier"],
                           CONFIG["fluid_tier_mult"])
        impure = form_display("dust_impure", color)
        concentrated = form_display("concentrated", color)

        if process == "roast":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:roast",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "oxygen", "amount": gas}],
                "outputs": [{"item": impure, "count": ymult},
                            {"fluid": "sulfur_dioxide", "amount": gas * 2 // 3}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
        elif process == "reduce":
            recipes.append({
                "id": f"gen:reduction_furnace:{color}:reduce",
                "machine": "reduction_furnace",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"item": form_display("dust", "carbon"), "count": 1}],
                "outputs": [{"item": impure, "count": ymult},
                            {"item": "Slag Dust", "count": 1},
                            {"fluid": "carbon_dioxide", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "reduction_furnace",
                                      tier_names, tier_eus, offsets),
            })
        elif process == "sinter":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:sinter",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1}],
                "outputs": [{"item": impure, "count": ymult}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
        elif process == "crystallize":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:calcine",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": form_display("crystal", color), "count": 1}],
                "outputs": [{"item": form_display("dust_pure", color), "count": 1},
                            {"fluid": "steam", "amount": gas // 2}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
        elif process == "dissolve":
            # crystallizer produces pure salt directly
            pass
        elif process == "cyanide":
            recipes.append({
                "id": "gen:chemical_reactor:%s:cyanide" % color,
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "cyanide_solution", "amount": gas},
                           {"fluid": "oxygen", "amount": gas // 2}],
                "outputs": [{"item": impure, "count": ymult},
                            {"fluid": "tailings", "amount": gas}],
                "energy": tier_energy(tier_name, "chemical_reactor",
                                      tier_names, tier_eus, offsets),
            })
        elif process == "chloride":
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:chloride",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "hydrochloric_acid", "amount": gas},
                           {"fluid": "chlorine", "amount": gas // 2}],
                "outputs": [{"item": impure, "count": ymult},
                            {"fluid": "tailings", "amount": gas}],
                "energy": tier_energy(tier_name, "chemical_reactor",
                                      tier_names, tier_eus, offsets),
            })
        elif process == "clean":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:clean",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1}],
                "outputs": [{"item": impure, "count": ymult}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
        elif process == "kroll":
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:chlorinate",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "chlorine", "amount": gas},
                           {"item": form_display("dust", "carbon"), "count": 1}],
                "outputs": [{"fluid": f"{color}_tetrachloride", "amount": gas},
                            {"fluid": "carbon_monoxide", "amount": gas}],
                "energy": tier_energy(tier_name, "chemical_reactor",
                                      tier_names, tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:kroll",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"fluid": f"{color}_tetrachloride", "amount": gas},
                           {"fluid": "molten_magnesium", "amount": gas // 2}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "magnesium_chloride", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "chemical_reactor",
                                      tier_names, tier_eus, offsets),
            })
        elif process == "coke":
            recipes.append({
                "id": f"gen:coke_oven:{color}:coke",
                "machine": "coke_oven",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "tar", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "coke_oven", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "coal_coke":
            recipes.append({
                "id": f"gen:coke_oven:{color}:coke",
                "machine": "coke_oven",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1}],
                "outputs": [{"item": "Coke Dust", "count": ymult},
                            {"fluid": "tar", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "coke_oven", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "mercury_roast":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:roast",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "oxygen", "amount": gas}],
                "outputs": [{"fluid": "mercury", "amount": 1000},
                            {"fluid": "sulfur_dioxide", "amount": gas * 2 // 3}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
        elif process == "blast":
            recipes.append({
                "id": f"gen:smelter:{color}:blast",
                "machine": "smelter",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"item": form_display("dust", "carbon"), "count": 1}],
                "outputs": [{"fluid": f"molten_{color}", "amount": 1000},
                            {"item": "Slag Dust", "count": 1},
                            {"fluid": "carbon_dioxide", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "smelter", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "zinc_roast":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:roast",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "oxygen", "amount": gas}],
                "outputs": [{"item": impure, "count": ymult},
                            {"fluid": "sulfur_dioxide", "amount": gas * 2 // 3}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
        elif process == "zinc_leach":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:roast",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "oxygen", "amount": gas}],
                "outputs": [{"item": impure, "count": ymult},
                            {"fluid": "sulfur_dioxide", "amount": gas * 2 // 3}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:leach",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": impure, "count": 1},
                           {"fluid": "sulfuric_acid", "amount": gas}],
                "outputs": [{"fluid": "zinc_sulfate_solution", "amount": gas},
                            {"item": "Slag Dust", "count": 1}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:electrolyzer:{color}:electrowin",
                "machine": "electrolyzer",
                "shaped": False,
                "inputs": [{"fluid": "zinc_sulfate_solution", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "sulfuric_acid", "amount": gas // 2},
                            {"fluid": "oxygen", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "electrolyzer", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "copper_smelting":
            recipes.append({
                "id": f"gen:smelter:{color}:matte",
                "machine": "smelter",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"item": "Sand", "count": 1}],
                "outputs": [{"item": impure, "count": ymult},
                            {"item": "Slag Dust", "count": 1},
                            {"fluid": "sulfur_dioxide", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "smelter", tier_names,
                                      tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:leach",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": impure, "count": 1},
                           {"fluid": "sulfuric_acid", "amount": gas}],
                "outputs": [{"fluid": "copper_sulfate_solution", "amount": gas}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:electrolyzer:{color}:electrowin",
                "machine": "electrolyzer",
                "shaped": False,
                "inputs": [{"fluid": "copper_sulfate_solution", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "sulfuric_acid", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "electrolyzer", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "nickel_smelting":
            recipes.append({
                "id": f"gen:smelter:{color}:matte",
                "machine": "smelter",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"item": "Sand", "count": 1}],
                "outputs": [{"item": impure, "count": ymult},
                            {"item": "Slag Dust", "count": 1},
                            {"fluid": "sulfur_dioxide", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "smelter", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "lead_smelting":
            recipes.append({
                "id": f"gen:smelter:{color}:bullion",
                "machine": "smelter",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"item": form_display("dust", "carbon"), "count": 1}],
                "outputs": [{"item": impure, "count": ymult},
                            {"item": "Slag Dust", "count": 1},
                            {"fluid": "sulfur_dioxide", "amount": gas // 3}],
                "energy": tier_energy(tier_name, "smelter", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "moly_roast":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:roast",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "oxygen", "amount": gas}],
                "outputs": [{"item": impure, "count": ymult},
                            {"fluid": "sulfur_dioxide", "amount": gas * 2 // 3}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:ammonia_leach",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": impure, "count": 1},
                           {"fluid": "ammonia", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "spent_lye", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "aluminum_bayer":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:calcine",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": form_display("crystal", color), "count": 1}],
                "outputs": [{"item": form_display("dust_pure", color), "count": 1},
                            {"fluid": "steam", "amount": gas // 2}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
            })
        elif process == "lithium_brine":
            recipes.append({
                "id": f"gen:electrolyzer:{color}:electrowin",
                "machine": "electrolyzer",
                "shaped": False,
                "inputs": [{"item": form_display("dust_pure", color), "count": 1},
                           {"fluid": "brine", "amount": gas}],
                "outputs": [{"fluid": f"molten_{color}", "amount": 1000},
                            {"fluid": "chlorine", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "electrolyzer", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "gold_cyanide":
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:leach",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "cyanide_solution", "amount": gas},
                           {"fluid": "oxygen", "amount": gas // 2}],
                "outputs": [{"fluid": "pregnant_gold_solution", "amount": gas},
                            {"fluid": "tailings", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:electrolyzer:{color}:electrowin",
                "machine": "electrolyzer",
                "shaped": False,
                "inputs": [{"fluid": "pregnant_gold_solution", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "barren_cyanide_solution", "amount": gas}],
                "energy": tier_energy(tier_name, "electrolyzer", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "silver_cyanide":
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:leach",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "cyanide_solution", "amount": gas},
                           {"fluid": "oxygen", "amount": gas // 2}],
                "outputs": [{"fluid": "pregnant_silver_solution", "amount": gas},
                            {"fluid": "tailings", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
            recipes.append({
                "id": f"gen:electrolyzer:{color}:electrowin",
                "machine": "electrolyzer",
                "shaped": False,
                "inputs": [{"fluid": "pregnant_silver_solution", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "barren_cyanide_solution", "amount": gas}],
                "energy": tier_energy(tier_name, "electrolyzer", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "pgm_separation":
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:leach",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "hydrochloric_acid", "amount": gas},
                           {"fluid": "chlorine", "amount": gas // 2}],
                "outputs": [{"fluid": "pgm_chloride_solution", "amount": gas},
                            {"fluid": "tailings", "amount": gas // 2}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
            precipitant = "ammonium_chloride" if color in ("platinum", "iridium") else "sodium_hydroxide_solution"
            waste = "acid_tailings" if precipitant == "ammonium_chloride" else "spent_lye"
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:precipitate",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"fluid": "pgm_chloride_solution", "amount": gas},
                           {"fluid": precipitant, "amount": gas // 2}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": waste, "amount": gas}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "gem_cut":
            recipes.append({
                "id": f"gen:ore_washer:{color}:cut",
                "machine": "ore_washer",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "water", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "tailings", "amount": gas}],
                "energy": tier_energy(tier_name, "ore_washer", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "graphite_purify":
            recipes.append({
                "id": f"gen:chemical_reactor:{color}:purify",
                "machine": "chemical_reactor",
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "hydrochloric_acid", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "acid_tailings", "amount": gas}],
                "energy": tier_energy(tier_name, "chemical_reactor", tier_names,
                                      tier_eus, offsets),
            })
        elif process == "redstone_roast":
            recipes.append({
                "id": f"gen:{CONFIG['machine']}:{color}:roast",
                "machine": CONFIG["machine"],
                "shaped": False,
                "inputs": [{"item": concentrated, "count": 1},
                           {"fluid": "oxygen", "amount": gas}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "sulfur_dioxide", "amount": gas * 2 // 3}],
                "energy": tier_energy(tier_name, CONFIG["machine"], tier_names,
                                      tier_eus, offsets),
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
