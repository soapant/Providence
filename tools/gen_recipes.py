#!/usr/bin/env python3
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gen_ores_json import form_display, load_colors, load_ore_flags

RELATIONS = [
    ("furnace", "raw_ore", 4, "ingot", 1, None, None),
]

SHAPED_RELATIONS = [
    ("crafting_table", "ingot", "block", 1, ("III", "III", "III")),
]

CUSTOM_RECIPES = []


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "material_data.csv")))
    ap.add_argument("--out", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "gen_recipes.json")))
    args = ap.parse_args()

    colors = load_colors(args.csv)
    flags = load_ore_flags(args.csv)
    recipes = []
    for color in colors:
        if color not in flags:
            continue
        for machine, in_form, in_count, out_form, out_count, time, energy in RELATIONS:
            entry = {
                "id": f"gen:{machine}:{color}:{in_form}>{out_form}",
                "machine": machine,
                "shaped": False,
                "inputs": [{"item": form_display(in_form, color), "count": in_count}],
                "outputs": [{"item": form_display(out_form, color), "count": out_count}],
            }
            if time is not None:
                entry["time"] = time
            if energy is not None:
                entry["energy"] = {"type": "eu", "euPerTick": energy[0], "minTier": energy[1]}
            recipes.append(entry)
    for color in colors:
        if color not in flags:
            continue
        for machine, in_form, out_form, out_count, pattern in SHAPED_RELATIONS:
            inputs = []
            for row in pattern:
                for ch in row:
                    if ch == '.':
                        inputs.append(None)
                    else:
                        inputs.append({"item": form_display(in_form, color), "count": 1})
            while len(inputs) < 9:
                inputs.append(None)
            recipes.append({
                "id": f"gen:{machine}:{color}:{in_form}>{out_form}",
                "machine": machine,
                "shaped": True,
                "inputs": inputs,
                "outputs": [{"item": form_display(out_form, color), "count": out_count}],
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
