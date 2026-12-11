#!/usr/bin/env python3
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root
from material_names import form_display
from material_csv import get, load_rows
from ore_recipes import energy, run_generator, stage_tier, stage_yield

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

NONMETALS = ("coal", "carbon", "diamond", "emerald", "lapis", "amethyst",
             "quartz", "redstone", "rock_salt")


def build(args, tier_names, tier_indices, tier_eus, offsets):
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        pure = form_display("dust_pure", color)
        ingot = form_display("ingot", color)
        molten = f"molten_{color}"
        cast_count = stage_yield(tier_index, 2.0)

        process = get(row, "process")

        if process == "gem_cut":
            continue

        if color == "mercury":
            cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
            recipes.append({
                "id": f"gen:{CONFIG['casting']}:{color}:ingot",
                "machine": CONFIG["casting"],
                "shaped": False,
                "inputs": [{"fluid": "mercury", "amount": CONFIG["molten_mb"]},
                           {"item": "Ingot Casting Mold", "count": 1}],
                "outputs": [{"item": ingot, "count": cast_count}],
                "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
            })
            continue

        if color == "aluminum":
            smelt_tier = stage_tier(tier_name, "electrolyzer", tier_names, offsets)
            recipes.append({
                "id": f"gen:electrolyzer:{color}:hall_heroult",
                "machine": "electrolyzer",
                "shaped": False,
                "inputs": [{"item": pure, "count": 1},
                           {"item": form_display("dust", "carbon"), "count": 1},
                           {"fluid": "cryolite", "amount": 100}],
                "outputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                            {"fluid": "carbon_dioxide", "amount": 500}],
                "energy": energy(smelt_tier, tier_eus, CONFIG["energy_mult"]),
            })
            cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
            for form, mold in CAST_FORMS:
                recipes.append({
                    "id": f"gen:{CONFIG['casting']}:{color}:{form}",
                    "machine": CONFIG["casting"],
                    "shaped": False,
                    "inputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                               {"item": mold, "count": 1}],
                    "outputs": [{"item": form_display(form, color), "count": cast_count}],
                    "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
                })
            continue

        if color == "lithium":
            cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
            for form, mold in CAST_FORMS:
                recipes.append({
                    "id": f"gen:{CONFIG['casting']}:{color}:{form}",
                    "machine": CONFIG["casting"],
                    "shaped": False,
                    "inputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                               {"item": mold, "count": 1}],
                    "outputs": [{"item": form_display(form, color), "count": cast_count}],
                    "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
                })
            continue

        if color in NONMETALS:
            feed = "Coke Dust" if color == "coal" else pure
            recipes.append({
                "id": f"gen:furnace:{color}:ingot",
                "machine": "furnace",
                "shaped": False,
                "inputs": [{"item": feed, "count": 1}],
                "outputs": [{"item": ingot, "count": 1}],
            })
            recipes.append({
                "id": f"gen:bender:{color}:plate",
                "machine": "bender",
                "shaped": False,
                "inputs": [{"item": ingot, "count": 1}],
                "outputs": [{"item": form_display("plate", color),
                             "count": 1}],
            })
            recipes.append({
                "id": f"gen:bender:{color}:rod",
                "machine": "bender",
                "shaped": False,
                "inputs": [{"item": ingot, "count": 1}],
                "outputs": [{"item": form_display("rod", color),
                             "count": 2}],
            })
            continue

        molten = f"molten_{color}"
        cast_count = stage_yield(tier_index, 2.0)

        if process == "blast":
            cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
            for form, mold in CAST_FORMS:
                recipes.append({
                    "id": f"gen:{CONFIG['casting']}:{color}:{form}",
                    "machine": CONFIG["casting"],
                    "shaped": False,
                    "inputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                               {"item": mold, "count": 1}],
                    "outputs": [{"item": form_display(form, color), "count": cast_count}],
                    "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
                })
            continue

        if color == "mercury":
            cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
            recipes.append({
                "id": f"gen:{CONFIG['casting']}:{color}:ingot",
                "machine": CONFIG["casting"],
                "shaped": False,
                "inputs": [{"fluid": "mercury", "amount": CONFIG["molten_mb"]},
                           {"item": "Ingot Casting Mold", "count": 1}],
                "outputs": [{"item": ingot, "count": cast_count}],
                "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
            })
            continue

        if color == "aluminum":
            smelt_tier = stage_tier(tier_name, "electrolyzer", tier_names, offsets)
            recipes.append({
                "id": f"gen:electrolyzer:{color}:hall_heroult",
                "machine": "electrolyzer",
                "shaped": False,
                "inputs": [{"item": pure, "count": 1},
                           {"item": form_display("dust", "carbon"), "count": 1},
                           {"fluid": "cryolite", "amount": 100}],
                "outputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                            {"fluid": "carbon_dioxide", "amount": 500}],
                "energy": energy(smelt_tier, tier_eus, CONFIG["energy_mult"]),
            })
            cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
            for form, mold in CAST_FORMS:
                recipes.append({
                    "id": f"gen:{CONFIG['casting']}:{color}:{form}",
                    "machine": CONFIG["casting"],
                    "shaped": False,
                    "inputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                               {"item": mold, "count": 1}],
                    "outputs": [{"item": form_display(form, color), "count": cast_count}],
                    "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
                })
            continue

        if color == "lithium":
            cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
            for form, mold in CAST_FORMS:
                recipes.append({
                    "id": f"gen:{CONFIG['casting']}:{color}:{form}",
                    "machine": CONFIG["casting"],
                    "shaped": False,
                    "inputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                               {"item": mold, "count": 1}],
                    "outputs": [{"item": form_display(form, color), "count": cast_count}],
                    "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
                })
            continue

        smelt_tier = stage_tier(tier_name, CONFIG["smelter"], tier_names, offsets)
        recipes.append({
            "id": f"gen:{CONFIG['smelter']}:{color}:melt",
            "machine": CONFIG["smelter"],
            "shaped": False,
            "inputs": [{"item": pure, "count": 1}],
            "outputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]}],
            "energy": energy(smelt_tier, tier_eus, CONFIG["energy_mult"]),
        })
        cast_tier = stage_tier(tier_name, CONFIG["casting"], tier_names, offsets)
        for form, mold in CAST_FORMS:
            recipes.append({
                "id": f"gen:{CONFIG['casting']}:{color}:{form}",
                "machine": CONFIG["casting"],
                "shaped": False,
                "inputs": [{"fluid": molten, "amount": CONFIG["molten_mb"]},
                           {"item": mold, "count": 1}],
                "outputs": [{"item": form_display(form, color), "count": cast_count}],
                "energy": energy(cast_tier, tier_eus, CONFIG["energy_mult"]),
            })
    return recipes


def main():
    root = project_root()
    run_generator(
        CONFIG,
        os.path.join(root, "assets", "gen_metal_recipes.json"),
        os.path.join(root, "core", ".gen_metal_cache.json"),
        __file__,
        build,
    )


if __name__ == "__main__":
    main()
