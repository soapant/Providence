#!/usr/bin/env python3
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from material_names import color_display, form_display, load_colors, load_ore_flags, load_leach_flags
from material_data import load_rows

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
    {"machine": "fluid_extractor", "in": "ingot", "in_count": 1, "out_fluid": "molten_{color}", "out_amount": 144, "any_material": True},
    {"machine": "bender", "mode": 1, "in": "ingot", "in_count": 1, "out": "plate", "out_count": 1, "time_mult": 1.0, "any_material": True},
    {"machine": "bender", "mode": 10, "in": "ingot", "in_count": 1, "out": "foil", "out_count": 8, "time_mult": 0.5, "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "plate", "out_count": 1, "time_mult": 1.0, "nonconsumable": [{"item": "Extruder Mold Plate", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "rod", "out_count": 2, "time_mult": 0.5, "nonconsumable": [{"item": "Extruder Mold Rod", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "bolt", "out_count": 4, "time_mult": 0.25, "nonconsumable": [{"item": "Extruder Mold Bolt", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "ring", "out_count": 4, "time_mult": 0.5, "nonconsumable": [{"item": "Extruder Mold Ring", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "gear", "out_count": 1, "time_mult": 2.0, "nonconsumable": [{"item": "Extruder Mold Gear", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "gear_small", "out_count": 2, "time_mult": 1.0, "nonconsumable": [{"item": "Extruder Mold Small Gear", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "rotor", "out_count": 1, "time_mult": 3.0, "nonconsumable": [{"item": "Extruder Mold Rotor", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out": "foil", "out_count": 4, "time_mult": 0.25, "nonconsumable": [{"item": "Extruder Mold Foil", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 9, "out": "block", "out_count": 1, "time_mult": 4.5, "nonconsumable": [{"item": "Extruder Mold Block", "count": 1}], "any_material": True},
    {"machine": "extruder", "in": "ingot", "in_count": 1, "out_wire": 1, "out_count": 2, "time_mult": 0.5, "nonconsumable": [{"item": "Extruder Mold Wire", "count": 1}], "any_material": True},
]

SHAPED_RELATIONS = [
    {"machine": "crafting_table", "in": "ingot", "out": "block", "out_count": 1,
     "pattern": ("III", "III", "III")},
    {"machine": "crafting_table", "in": "nugget", "out": "ingot", "out_count": 1,
     "pattern": ("III", "III", "III")},
]

CUSTOM_RECIPES = []

VOLTAGE_MATERIAL_FORMS = {
    "ingot", "plate", "foil", "rod", "long_rod", "bolt", "ring", "gear",
    "gear_small", "rotor", "wire", "pipe", "block", "dust", "dust_pure",
    "lamination", "winding", "cage", "barrel", "piston_rod", "piston_head",
    "base_cap", "gland", "piston_body", "piston_ring", "pin", "casing",
    "impeller", "rollers", "pulley", "channel", "busbar", "frame",
    "probe", "flow_tube", "sheath",
}

VOLTAGE_PART_FORMS = {
    "motor": "Electric Motor",
    "piston": "Electric Piston",
    "conveyor": "Conveyor Module",
    "emitter": "Emitter",
    "field_generator": "Field Generator",
    "chip": "Chip",
    "breaker": "Breaker",
    "contactor": "Contactor",
    "connector": "Connector",
    "fuse": "Fuse",
}

GENERIC_RELATIONS = [
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "Copper Clad Laminate", "count": 1}, {"voltage_form": "wire", "count": 1},
                {"item": "Solder 1x Wire", "count": 2}, {"fluid": "ferric_chloride", "amount": 50}],
     "out": {"item": "Circuit Board", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "Steel Ball", "count": 6}, {"item": "Steel Retainer", "count": 1},
                {"item": "Grease", "count": 1}],
     "out": {"item": "Ball Bearing", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "Rubber", "count": 1}, {"item": "Tin Case", "count": 1}, {"item": "Tin Spring", "count": 1}],
     "out": {"item": "Lip Seal", "count": 1}},
]

VOLTAGE_RELATIONS = [
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "SMC Core", "count": 1}, {"voltage_form": "winding", "count": 6}, {"voltage_form": "cage", "count": 1},
                {"item": "Steel Shaft", "count": 1}, {"item": "Cast Iron Housing", "count": 1},
                {"item": "Ball Bearing", "count": 2}, {"item": "Resin", "count": 1}],
     "out": {"voltage_part": "motor", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"voltage_form": "barrel", "count": 1}, {"voltage_form": "piston_rod", "count": 1}, {"voltage_form": "piston_head", "count": 1},
                {"voltage_form": "base_cap", "count": 1}, {"voltage_form": "gland", "count": 1}, {"item": "Lip Seal", "count": 2}],
     "out": {"voltage_part": "piston", "count": 1}},
    {"machine": "assembler", "mode": 1,
     "inputs": [{"voltage_form": "piston_body", "count": 1}, {"voltage_form": "piston_ring", "count": 3}, {"voltage_form": "pin", "count": 1}],
     "out": {"voltage_part": "piston", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"voltage_form": "casing", "count": 1}, {"voltage_form": "impeller", "count": 1}, {"item": "Steel Shaft", "count": 1},
                {"item": "Mechanical Seal", "count": 1}, {"item": "Ball Bearing", "count": 2},
                {"voltage_part": "motor", "count": 1}],
     "out": {"voltage_part": "piston", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"voltage_form": "channel", "count": 2}, {"voltage_form": "rollers", "count": 2},
                {"item": "Steel Shaft", "count": 2}, {"item": "Ball Bearing", "count": 4},
                {"voltage_form": "pulley", "count": 2}, {"voltage_form": "gear", "count": 1}, {"voltage_part": "motor", "count": 1}],
     "out": {"voltage_part": "conveyor", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "Molded Housing", "count": 1}, {"item": "Contact Tip", "count": 2},
                {"voltage_form": "busbar", "count": 2}, {"voltage_form": "winding", "count": 4}, {"item": "Solid Core", "count": 1},
                {"voltage_form": "plate", "count": 2}, {"item": "Steel Spring", "count": 1}],
     "out": {"voltage_part": "contactor", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"voltage_form": "wire", "count": 1}, {"item": "Ceramic Tube", "count": 1}, {"item": "Quartz Dust", "count": 1},
                {"item": "Brass Ring", "count": 2}],
     "out": {"voltage_part": "fuse", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "Contact Pin", "count": 2}, {"voltage_form": "casing", "count": 1},
                {"item": "Molded Housing", "count": 1}],
     "out": {"voltage_part": "connector", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "Silicon Die", "count": 1}, {"voltage_form": "frame", "count": 1}, {"voltage_form": "wire", "count": 1},
                {"item": "Molding Compound", "count": 1}, {"voltage_form": "casing", "count": 1}],
     "out": {"voltage_part": "chip", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"voltage_form": "probe", "count": 1}, {"voltage_part": "chip", "count": 1},
                {"voltage_part": "connector", "count": 1}, {"item": "Resin", "count": 1}],
     "out": {"item": "Level Sensor", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"voltage_form": "flow_tube", "count": 1}, {"voltage_form": "winding", "count": 4},
                {"item": "Platinum Foil", "count": 2}, {"voltage_part": "chip", "count": 1}, {"voltage_part": "connector", "count": 1}],
     "out": {"item": "Flow Meter", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "Chromel 1x Wire", "count": 1}, {"item": "Alumel 1x Wire", "count": 1},
                {"voltage_form": "sheath", "count": 1}, {"item": "Magnesium Oxide Dust", "count": 1},
                {"voltage_part": "connector", "count": 1}],
     "out": {"item": "Thermocouple", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"item": "LED Die", "count": 1}, {"item": "Aluminium Frame", "count": 1}, {"item": "Gold 1x Wire", "count": 1},
                {"item": "Aluminium Lens", "count": 1}, {"item": "Molding Compound", "count": 1},
                {"voltage_part": "chip", "count": 1}],
     "out": {"voltage_part": "emitter", "count": 1}},
    {"machine": "assembler", "mode": 1,
     "inputs": [{"item": "Piezo Disc", "count": 1}, {"item": "Molded Housing", "count": 1}],
     "out": {"voltage_part": "emitter", "count": 1}},
    {"machine": "assembler", "mode": 0,
     "inputs": [{"voltage_form": "winding", "count": 16}, {"item": "Solid Core", "count": 1}, {"item": "Resin", "count": 2},
                {"voltage_part": "chip", "count": 1}, {"voltage_form": "busbar", "count": 1}],
     "out": {"voltage_part": "field_generator", "count": 1}},
    {"machine": "assembler", "mode": 1,
     "inputs": [{"item": "NbTi 1x Wire", "count": 8}, {"item": "Solid Core", "count": 1},
                {"item": "Resin", "count": 2}, {"voltage_part": "chip", "count": 1}, {"voltage_form": "busbar", "count": 1},
                {"item": "Cryostat", "count": 1}, {"item": "Ceramic Fibre Insulation", "count": 2},
                {"fluid": "helium", "amount": 200}],
     "out": {"voltage_part": "field_generator", "count": 1}},
]

CRAFTING_RELATIONS = [
    {"machine": "crafting_table",
     "inputs": [{"item": "SMC Core", "count": 1}, {"item": "Tin Winding", "count": 6}, {"item": "Tin Cage", "count": 1},
                {"item": "Steel Shaft", "count": 1}, {"item": "Cast Iron Housing", "count": 1},
                {"item": "Ball Bearing", "count": 2}, {"item": "Resin", "count": 1}],
     "out": {"item": "ULV Electric Motor", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "SMC Core", "count": 1}, {"item": "Tin Winding", "count": 6},
                {"item": "Neodymium Magnet", "count": 2}, {"item": "Steel Shaft", "count": 1},
                {"item": "Cast Iron Housing", "count": 1}, {"item": "Ball Bearing", "count": 2},
                {"item": "Resin", "count": 1}],
     "out": {"item": "ULV Electric Motor", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin Barrel", "count": 1}, {"item": "Tin Piston Rod", "count": 1},
                {"item": "Tin Piston Head", "count": 1}, {"item": "Tin Base Cap", "count": 1},
                {"item": "Tin Gland", "count": 1}, {"item": "Lip Seal", "count": 2}],
     "out": {"item": "ULV Electric Piston", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin Piston Body", "count": 1}, {"item": "Tin Piston Ring", "count": 3},
                {"item": "Tin Pin", "count": 1}],
     "out": {"item": "ULV Electric Piston", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin Casing", "count": 1}, {"item": "Tin Impeller", "count": 1},
                {"item": "Steel Shaft", "count": 1}, {"item": "Mechanical Seal", "count": 1},
                {"item": "Ball Bearing", "count": 2}, {"item": "ULV Electric Motor", "count": 1}],
     "out": {"item": "ULV Electric Pump", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin Channel", "count": 2}, {"item": "Tin Rollers", "count": 2},
                {"item": "Steel Shaft", "count": 2}, {"item": "Ball Bearing", "count": 4},
                {"item": "Tin Pulley", "count": 2}, {"item": "Tin Gear", "count": 1},
                {"item": "ULV Electric Motor", "count": 1}],
     "out": {"item": "ULV Conveyor Module", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Molded Housing", "count": 1}, {"item": "Contact Tip", "count": 2},
                {"item": "Tin Busbar", "count": 2}, {"item": "Tin Winding", "count": 4},
                {"item": "Solid Core", "count": 1}, {"item": "Tin Plate", "count": 2},
                {"item": "Steel Spring", "count": 1}],
     "out": {"item": "ULV Contactor", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin 1x Wire", "count": 1}, {"item": "Ceramic Tube", "count": 1},
                {"item": "Quartz Dust", "count": 1}, {"item": "Brass Ring", "count": 2}],
     "out": {"item": "ULV Fuse", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Contact Pin", "count": 2}, {"item": "Tin Casing", "count": 1},
                {"item": "Molded Housing", "count": 1}],
     "out": {"item": "ULV Connector", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Silicon Die", "count": 1}, {"item": "Tin Frame", "count": 1},
                {"item": "Tin 1x Wire", "count": 1}, {"item": "Molding Compound", "count": 1},
                {"item": "Tin Casing", "count": 1}],
     "out": {"item": "ULV Chip", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin Probe", "count": 1}, {"item": "ULV Chip", "count": 1},
                {"item": "ULV Connector", "count": 1}, {"item": "Resin", "count": 1}],
     "out": {"item": "Level Sensor", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin Flow Tube", "count": 1}, {"item": "Tin Winding", "count": 4},
                {"item": "Platinum Foil", "count": 2}, {"item": "ULV Chip", "count": 1},
                {"item": "ULV Connector", "count": 1}],
     "out": {"item": "Flow Meter", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Chromel 1x Wire", "count": 1}, {"item": "Alumel 1x Wire", "count": 1},
                {"item": "Tin Sheath", "count": 1},
                {"item": "Magnesium Oxide Dust", "count": 1}, {"item": "ULV Connector", "count": 1}],
     "out": {"item": "Thermocouple", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "LED Die", "count": 1}, {"item": "Aluminium Frame", "count": 1},
                {"item": "Gold 1x Wire", "count": 1}, {"item": "Aluminium Lens", "count": 1},
                {"item": "Molding Compound", "count": 1}, {"item": "ULV Chip", "count": 1}],
     "out": {"item": "ULV Emitter", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Piezo Disc", "count": 1}, {"item": "Molded Housing", "count": 1}],
     "out": {"item": "ULV Emitter", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "Tin Winding", "count": 16}, {"item": "Solid Core", "count": 1},
                {"item": "Resin", "count": 2}, {"item": "ULV Chip", "count": 1}, {"item": "Tin Busbar", "count": 1}],
     "out": {"item": "ULV Field Generator", "count": 1}},
    {"machine": "crafting_table",
     "inputs": [{"item": "NbTi 1x Wire", "count": 8}, {"item": "Solid Core", "count": 1},
                {"item": "Resin", "count": 2}, {"item": "ULV Chip", "count": 1}, {"item": "Tin Busbar", "count": 1},
                {"item": "Cryostat", "count": 1}, {"item": "Ceramic Fibre Insulation", "count": 2},
                {"fluid": "helium", "amount": 200}],
     "out": {"item": "ULV Field Generator", "count": 1}},
]


def voltage_material_item(form, material):
    if form == "wire":
        return f"{color_display(material)} 1x Wire"
    return form_display(form, material)


def voltage_resolve_token(token, tier_name, tier_material):
    if "voltage_form" in token:
        form = token["voltage_form"]
        if form not in VOLTAGE_MATERIAL_FORMS:
            raise SystemExit(f"gen_recipes: unknown voltage_form '{form}'")
        return {"item": voltage_material_item(form, tier_material),
                "count": token.get("count", 1)}
    if "voltage_part" in token:
        part = token["voltage_part"]
        if part not in VOLTAGE_PART_FORMS:
            raise SystemExit(f"gen_recipes: unknown voltage_part '{part}'")
        return {"item": f"{tier_name} {VOLTAGE_PART_FORMS[part]}",
                "count": token.get("count", 1)}
    if "fluid" in token:
        return {"fluid": token["fluid"], "amount": token["amount"]}
    if "item" in token:
        return {"item": token["item"], "count": token.get("count", 1)}
    raise SystemExit(f"gen_recipes: bad voltage relation token {token!r}")

BASE_TIME = 20


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--data", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "material_data.json")))
    ap.add_argument("--voltage-data", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "voltage_data.json")))
    ap.add_argument("--part-materials", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "core", "part_materials.json")))
    ap.add_argument("--out", default=os.path.normpath(os.path.join(os.path.dirname(__file__), "..", "assets", "gen_recipes.json")))
    args = ap.parse_args()

    part_materials = {}
    if args.part_materials and os.path.exists(args.part_materials):
        with open(args.part_materials, encoding="utf-8") as f:
            part_materials = {str(k): {str(m) for m in v}
                              for k, v in json.load(f).items()}
    colors = load_colors(args.data)
    flags = load_ore_flags(args.data)
    leach = load_leach_flags(args.data)
    material_rows = {r["name"]: r for r in load_rows(args.data)}
    tier_eu = {r["name"]: int(float(r.get("eu_per_tick") or 0))
               for r in load_rows(args.voltage_data)}
    voltage_rows = load_rows(args.voltage_data)
    tier_materials = {r["name"]: r.get("ingotMaterial") for r in voltage_rows}
    recipes = []
    for color in colors:
        time_value = float(material_rows.get(color, {}).get("timeValue") or 1)
        for rel in RELATIONS:
            if not rel.get("any_material") and color not in flags:
                continue
            if rel["in"] == "concentrated" and color in leach:
                continue
            out_form = rel.get("out")
            if out_form is not None and out_form in part_materials and color not in part_materials[out_form]:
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
                "inputs": [{"item": form_display(rel["in"], color), "count": rel["in_count"]}] + rel.get("nonconsumable", []),
                "outputs": [output],
            }
            if rel.get("mode") is not None:
                entry["mode"] = rel["mode"]
            if rel.get("time_mult") is not None:
                entry["time"] = max(1, int(round(BASE_TIME * rel["time_mult"] * time_value)))
            if rel.get("tier") is not None:
                entry["energy"] = {"type": "eu",
                                   "euPerTick": tier_eu.get(rel["tier"], 2),
                                   "minTier": rel["tier"]}
            elif rel.get("energy") is not None:
                entry["energy"] = {"type": "eu", "euPerTick": rel["energy"][0], "minTier": rel["energy"][1]}
            recipes.append(entry)
    skipped_tiers = []
    for tier_row in voltage_rows:
        tier_name = tier_row["name"]
        tier_material = tier_materials.get(tier_name)
        if VOLTAGE_RELATIONS and not tier_material:
            skipped_tiers.append(tier_name)
            continue
        voltage_time_value = float(
            material_rows.get(tier_material or "", {}).get("timeValue") or 1)
        for vi, rel in enumerate(VOLTAGE_RELATIONS):
            entry = {
                "id": f"genv:{rel['machine']}:{tier_name}:{vi}",
                "machine": rel["machine"],
                "shaped": False,
                "inputs": [voltage_resolve_token(t, tier_name, tier_material)
                           for t in rel["inputs"]]
                          + rel.get("nonconsumable", []),
                "outputs": [voltage_resolve_token(rel["out"], tier_name,
                                                   tier_material)],
                "energy": {"type": "eu",
                           "euPerTick": tier_eu.get(tier_name, 2),
                           "minTier": tier_name},
            }
            if rel.get("mode") is not None:
                entry["mode"] = rel["mode"]
            if rel.get("time_mult") is not None:
                entry["time"] = max(
                    1, int(round(BASE_TIME * rel["time_mult"]
                                 * voltage_time_value)))
            recipes.append(entry)
    if skipped_tiers:
        print("gen_recipes: tiers without ingotMaterial skipped: "
              + ", ".join(skipped_tiers), file=sys.stderr)
    for ci, rel in enumerate(CRAFTING_RELATIONS):
        recipes.append({
            "id": f"genc:crafting_table:{ci}",
            "machine": rel["machine"],
            "shaped": False,
            "inputs": [{**t} for t in rel["inputs"]],
            "outputs": [{**rel["out"]}],
        })
    ulv_name = voltage_rows[0]["name"] if voltage_rows else "ULV"
    ulv_material = tier_materials.get(ulv_name)
    for gi, rel in enumerate(GENERIC_RELATIONS):
        recipes.append({
            "id": f"geng:{rel['machine']}:{gi}",
            "machine": rel["machine"],
            "shaped": False,
            "inputs": [voltage_resolve_token(
                t, ulv_name, ulv_material) for t in rel["inputs"]],
            "outputs": [voltage_resolve_token(
                rel["out"], ulv_name, ulv_material)],
        })
        if rel["machine"] != "crafting_table":
            recipes.append({
                "id": f"geng:crafting_table:{gi}",
                "machine": "crafting_table",
                "shaped": False,
                "inputs": [voltage_resolve_token(
                    t, ulv_name, ulv_material) for t in rel["inputs"]],
                "outputs": [voltage_resolve_token(
                    rel["out"], ulv_name, ulv_material)],
            })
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
