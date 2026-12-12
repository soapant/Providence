#!/usr/bin/env python3
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from material_names import color_display, form_display, load_colors, load_ore_flags, load_leach_flags

RELATIONS = [
    {"machine": "furnace", "in": "raw_ore", "in_count": 4, "out": "ingot", "out_count": 1},
    {"machine": "furnace", "in": "crushed", "in_count": 3, "out": "ingot", "out_count": 1},
    {"machine": "furnace", "in": "concentrated", "in_count": 3, "out": "ingot", "out_count": 1},
    {"machine": "furnace", "in": "dust_impure", "in_count": 2, "out": "ingot", "out_count": 1},
    {"machine": "furnace", "in": "dust_pure", "in_count": 2, "out": "ingot", "out_count": 1},
    {"machine": "wiremill", "mode": 1, "in": "ingot", "in_count": 1, "out_wire": 1, "out_count": 2, "any_material": True},
    {"machine": "wiremill", "mode": 2, "in": "ingot", "in_count": 1, "out_wire": 2, "out_count": 1, "any_material": True},
    {"machine": "wiremill", "mode": 3, "in": "ingot", "in_count": 1, "out": "wire_fine", "out_count": 8, "any_material": True},
    {"machine": "wiremill", "mode": 4, "in": "ingot", "in_count": 2, "out_wire": 4, "out_count": 1, "any_material": True},
    {"machine": "wiremill", "mode": 8, "in": "ingot", "in_count": 4, "out_wire": 8, "out_count": 1, "any_material": True},
    {"machine": "wiremill", "mode": 16, "in": "ingot", "in_count": 8, "out_wire": 16, "out_count": 1, "any_material": True},
    {"machine": "wiremill", "mode": 32, "in": "ingot", "in_count": 16, "out_wire": 32, "out_count": 1, "any_material": True},
    {"machine": "wiremill", "mode": 64, "in": "ingot", "in_count": 32, "out_wire": 64, "out_count": 1, "any_material": True},
    {"machine": "fluid_extractor", "in": "ingot", "in_count": 1, "out_fluid": "molten_{color}", "out_amount": 144, "in_extra": [{"item": "Ingot Casting Mold", "count": 1}], "any_material": True},
]

SHAPED_RELATIONS = [
    {"machine": "crafting_table", "in": "ingot", "out": "block", "out_count": 1,
     "pattern": ("III", "III", "III")},
    {"machine": "crafting_table", "in": "nugget", "out": "ingot", "out_count": 1,
     "pattern": ("III", "III", "III")},
]

CUSTOM_RECIPES = []


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--data", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "material_data.json")))
    ap.add_argument("--out", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "gen_recipes.json")))
    args = ap.parse_args()

    colors = load_colors(args.data)
    flags = load_ore_flags(args.data)
    leach = load_leach_flags(args.data)
    recipes = []
    for color in colors:
        for rel in RELATIONS:
            if not rel.get("any_material") and color not in flags:
                continue
            if rel["in"] == "concentrated" and color in leach:
                continue
            if rel.get("out_fluid") is not None:
                out_fluid = rel["out_fluid"].replace("{color}", color)
                out_slug = out_fluid
                output = {"fluid": out_fluid, "amount": rel["out_amount"]}
            elif rel.get("out_wire") is not None:
                out_name = f"{color_display(color)} {rel['out_wire']}x Wire"
                out_slug = f"wire_{rel['out_wire']}x"
                output = {"item": out_name, "count": rel["out_count"]}
            else:
                out_name = form_display(rel["out"], color)
                out_slug = rel["out"]
                output = {"item": out_name, "count": rel["out_count"]}
            entry = {
                "id": f"gen:{rel['machine']}:{color}:{rel['in']}>{out_slug}",
                "machine": rel["machine"],
                "shaped": False,
                "inputs": [{"item": form_display(rel["in"], color), "count": rel["in_count"]}] + rel.get("in_extra", []),
                "outputs": [output],
            }
            if rel.get("mode") is not None:
                entry["mode"] = rel["mode"]
            if rel.get("time") is not None:
                entry["time"] = rel["time"]
            if rel.get("energy") is not None:
                entry["energy"] = {"type": "eu", "euPerTick": rel["energy"][0], "minTier": rel["energy"][1]}
            recipes.append(entry)
    for color in colors:
        for rel in SHAPED_RELATIONS:
            inputs = []
            for row in rel["pattern"]:
                for ch in row:
                    if ch == '.':
                        inputs.append(None)
                    else:
                        inputs.append({"item": form_display(rel["in"], color), "count": 1})
            while len(inputs) < 9:
                inputs.append(None)
            recipes.append({
                "id": f"gen:{rel['machine']}:{color}:{rel['in']}>{rel['out']}",
                "machine": rel["machine"],
                "shaped": True,
                "inputs": inputs,
                "outputs": [{"item": form_display(rel["out"], color), "count": rel["out_count"]}],
            })
    recipes.extend(CUSTOM_RECIPES)

    os.makedirs(os.path.dirname(args.out) or ".", exist_ok=True)
    tmp = args.out + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"recipes": recipes}, f, indent=2)
        f.write("\n")
    os.replace(tmp, args.out)
    print(f"{args.out} ({len(recipes)} recipes)")


if __name__ == "__main__":
    main()
