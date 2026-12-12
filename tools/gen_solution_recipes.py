#!/usr/bin/env python3
import os
import sys
import json

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root
from material_names import form_display
from material_data import get, load_rows, optional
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
    "sodium_hydroxide_solution": "spent_lye",
}


def resolve(v, ctx):
    if isinstance(v, str):
        if v.startswith("{") and v.endswith("}") and v[1:-1] in ctx:
            return ctx[v[1:-1]]
        out=v
        for k,val in ctx.items():
            out=out.replace('{'+k+'}', str(val))
        return out
    if isinstance(v, list): return [resolve(x,ctx) for x in v]
    if isinstance(v, dict): return {k:resolve(x,ctx) for k,x in v.items()}
    return v


def build(args, tier_names, tier_indices, tier_eus, offsets):
    routes = {}
    if args.routes_json and os.path.exists(args.routes_json):
        routes = json.load(open(args.routes_json))
    recipes = []
    for row in load_rows(args.data):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        process = optional(get(row, "process"))
        purify = optional(get(row, "purify_fluid"))
        precipitant = optional(get(row, "precipitant"))
        has_crystal = (get(row, "hasCrystal") or "").strip().lower() in ("yes", "true", "1")
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        ymult = stage_yield(tier_index, 1.5)
        route = routes.get(process, {})
        emit_purifier = route.get("purifier", True)

        if emit_purifier and not has_crystal:
            tier = stage_tier(tier_name, "purifier", tier_names, offsets)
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
        if not solution:
            continue
        amount = fluid_amount(CONFIG["fluid_mb"], tier_index,
                              CONFIG["fluid_min_tier"],
                              CONFIG["fluid_tier_mult"])
        ctx = {
            "color": color,
            "pure": form_display("dust_pure", color),
            "impure": form_display("dust_impure", color),
            "crystal": form_display("crystal", color),
            "solution": solution,
            "precipitant": precipitant or "sodium_carbonate",
            "amount": amount,
            "amount_half": max(1, amount // 2),
            "ymult": ymult,
        }
        sol = route.get("solution")
        if isinstance(sol, dict) and "machine" in sol:
            tier = stage_tier(tier_name, sol["machine"], tier_names, offsets)
            recipe = {
                "id": f"gen:{sol['machine']}:{color}:{sol['id']}",
                "machine": sol["machine"],
                "shaped": False,
                "inputs": resolve(sol.get("inputs", []), ctx),
                "outputs": resolve(sol.get("outputs", []), ctx),
                "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
            }
            recipes.append(recipe)
            continue

        mode = sol.get("mode") if isinstance(sol, dict) else None
        if mode == "crystallize_or_precipitate":
            if precipitant:
                tier = stage_tier(tier_name, CONFIG["machine"], tier_names, offsets)
                solid = (form_display("crystal", color) if has_crystal
                         else form_display("dust_impure", color))
                recipes.append({
                    "id": f"gen:{CONFIG['machine']}:{color}:precipitation",
                    "machine": CONFIG["machine"],
                    "shaped": False,
                    "inputs": [{"fluid": solution, "amount": amount},
                               {"fluid": precipitant, "amount": amount // 2}],
                    "outputs": [{"item": solid, "count": ymult},
                                {"fluid": PRECIPITANT_WASTE.get(precipitant, "acid_tailings"),
                                 "amount": amount}],
                    "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
                })
            else:
                tier = stage_tier(tier_name, "crystallizer", tier_names, offsets)
                solid = (form_display("crystal", color) if has_crystal
                         else form_display("dust_pure", color))
                recipes.append({
                    "id": f"gen:crystallizer:{color}:crystal",
                    "machine": "crystallizer",
                    "shaped": False,
                    "inputs": [{"fluid": solution, "amount": amount}],
                    "outputs": [{"item": solid, "count": ymult},
                                {"fluid": "spent_lye", "amount": amount}],
                    "energy": energy(tier, tier_eus, CONFIG["energy_mult"]),
                })
            if has_crystal:
                ctier = stage_tier(tier_name, "roaster", tier_names, offsets)
                recipes.append({
                    "id": f"gen:roaster:{color}:calcine",
                    "machine": "roaster",
                    "shaped": False,
                    "inputs": [{"item": form_display("crystal", color),
                                "count": 1}],
                    "outputs": [{"item": form_display("dust_pure", color),
                                 "count": ymult},
                                {"fluid": "steam",
                                 "amount": max(1, amount // 2)}],
                    "energy": energy(ctier, tier_eus, CONFIG["energy_mult"]),
                })
        elif mode == "crystallize_dissolve":
            tier = stage_tier(tier_name, "crystallizer", tier_names, offsets)
            recipes.append({
                "id": f"gen:crystallizer:{color}:salt",
                "machine": "crystallizer",
                "shaped": False,
                "inputs": [{"fluid": solution, "amount": amount}],
                "outputs": [{"item": form_display("dust_pure", color), "count": ymult},
                            {"fluid": "spent_brine", "amount": amount}],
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
