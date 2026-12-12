#!/usr/bin/env python3
import os
import sys
import json

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root
from material_names import form_display, color_display
from material_data import get, load_rows, optional, parse_weighted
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


def resolve_value(v, ctx):
    if isinstance(v, str):
        if v.startswith("{") and v.endswith("}") and v[1:-1] in ctx:
            return ctx[v[1:-1]]
        out = v
        for k, val in ctx.items():
            out = out.replace("{" + k + "}", str(val))
        if out == v:
            return v
        # whole-string numeric token already handled; allow numeric strings
        return out
    if isinstance(v, list):
        return [resolve_value(x, ctx) for x in v]
    if isinstance(v, dict):
        return {k: resolve_value(x, ctx) for k, x in v.items()}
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
        if not process or process not in routes:
            continue
        route = routes[process]
        steps = route.get("steps", [])
        if not steps:
            continue
        tier_name = get(row, "maxTier")
        tier_index = tier_indices.get(tier_name, 0)
        ymult = stage_yield(tier_index, 1.5)
        gas = fluid_amount(CONFIG["oxygen_mb"], tier_index,
                           CONFIG["fluid_min_tier"],
                           CONFIG["fluid_tier_mult"])
        display = color_display(color)
        gem = f"{display} Gem"
        route_extra = {}
        for part in [p.strip() for p in (get(row, "routeExtra") or "").split(";") if p.strip()]:
            if "=" in part:
                k, _, v = part.partition("=")
                route_extra[k.strip()] = v.strip()
            elif ":" in part:
                k, _, v = part.rpartition(":")
                route_extra[k.strip()] = v.strip()
            else:
                route_extra[part] = True
        ctx = {
            "color": color,
            "display": display,
            "concentrated": form_display("concentrated", color),
            "impure": form_display("dust_impure", color),
            "pure": form_display("dust_pure", color),
            "crystal": form_display("crystal", color),
            "molten": f"molten_{color}",
            "tetrachloride": f"{color}_tetrachloride",
            "gem": gem,
            "ymult": ymult,
            "gas": gas,
            "gas_half": max(1, gas // 2),
            "gas_quarter": max(1, gas // 4),
            "gas_third": max(1, gas // 3),
            "gas2_3": max(1, gas * 2 // 3),
            "gas_9_10": max(1, gas * 9 // 10),
            "gas_1_10": max(1, gas // 10),
            "precipitant": optional(get(row, "precipitant")) or "",
        }
        ctx.update(route_extra)
        for step in steps:
            when = step.get("when")
            if when:
                k, _, v = when.partition("=")
                if str(ctx.get(k, "")) != v:
                    continue
            recipe = {
                "id": f"gen:{step['machine']}:{color}:{step['id']}",
                "machine": step["machine"],
                "shaped": False,
                "inputs": resolve_value(step.get("inputs", []), ctx),
                "outputs": resolve_value(step.get("outputs", []), ctx),
                "energy": tier_energy(tier_name, step["machine"], tier_names,
                                      tier_eus, offsets),
            }
            # normalize amount/count strings that became numeric strings
            for side in ("inputs", "outputs"):
                for ing in recipe[side]:
                    for k in ("count", "amount"):
                        if k in ing and isinstance(ing[k], str) and ing[k].isdigit():
                            ing[k] = int(ing[k])
            recipes.append(recipe)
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
