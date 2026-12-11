#!/usr/bin/env python3
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root
from material_names import color_display, form_display
from material_csv import get, load_rows, optional, parse_weighted
from ore_recipes import energy, fluid_amount, run_generator, stage_tier, TIER_YIELD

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


def byproduct_name(token):
    if token.endswith("_dust"):
        return color_display(token)
    return form_display(CONFIG["byproduct_form"], token)


def build(args, tier_names, tier_indices, tier_eus, offsets):
    recipes = []
    for row in load_rows(args.csv):
        color = get(row, "name")
        if not color or get(row, "hasOre").lower() not in ("yes", "true", "1"):
            continue
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        stage_tier_name = stage_tier(tier_name, CONFIG["machine"], tier_names,
                                     offsets)
        eu_per_tick = tier_eus.get(stage_tier_name, 2) * CONFIG["energy_mult"]
        ymult = TIER_YIELD[min(tier_index, len(TIER_YIELD) - 1)]
        fluid = optional(get(row, "crush_fluid"))
        fluid_out = optional(get(row, "crush_output_fluid"))
        chanced = parse_weighted(optional(get(row, "crush_chanced_outputs")))

        for stage_index, (in_form, out_form) in enumerate(CRUSH_STAGES):
            inputs = [{"item": form_display(in_form, color), "count": 1}]
            if fluid:
                inputs.append({"fluid": fluid,
                               "amount": fluid_amount(CONFIG["fluid_mb"],
                                                      tier_index,
                                                      CONFIG["fluid_min_tier"],
                                                      CONFIG["fluid_tier_mult"])})
            outputs = [{"item": form_display(out_form, color), "count": 1}]
            if fluid_out:
                outputs.append({"fluid": fluid_out,
                                "amount": fluid_amount(CONFIG["fluid_out_mb"],
                                                       tier_index,
                                                       CONFIG["fluid_min_tier"],
                                                       CONFIG["fluid_tier_mult"])})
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
                "energy": energy(stage_tier_name, tier_eus,
                                 CONFIG["energy_mult"]),
            })
    return recipes


def main():
    root = project_root()
    run_generator(
        CONFIG,
        os.path.join(root, "assets", "gen_ore_processing.json"),
        os.path.join(root, "core", ".gen_ore_processing_cache.json"),
        __file__,
        build,
    )


if __name__ == "__main__":
    main()
