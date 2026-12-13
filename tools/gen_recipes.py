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

def _vf(form, count=1):
    return {"voltage_form": form, "count": count}


def _vp(part, count=1):
    return {"voltage_part": part, "count": count}


def _it(name, count=1):
    return {"item": name, "count": count}


def _fl(name, amount):
    return {"fluid": name, "amount": amount}


GENERIC_RELATIONS = [
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Copper Clad Laminate"), _vf("wire"),
                _it("Solder 1x Wire", 2), _fl("ferric_chloride", 50)],
     "out": _it("Circuit Board")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Steel Ball", 6), _it("Steel Retainer"),
                _it("Grease")],
     "out": _it("Ball Bearing")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Rubber"), _it("Steel Case"), _it("Steel Spring")],
     "out": _it("Lip Seal")},
]

VOLTAGE_RELATIONS = [
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("SMC Core"), _vf("winding", 6), _vf("cage"),
                _it("Steel Shaft"), _it("Cast Iron Housing"),
                _it("Ball Bearing", 2), _it("Resin")],
     "out": _vp("motor")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_vf("barrel"), _vf("piston_rod"), _vf("piston_head"),
                _vf("base_cap"), _vf("gland"), _it("Lip Seal", 2)],
     "out": _vp("piston")},
    {"machine": "assembler", "mode": 1,
     "inputs": [_vf("piston_body"), _vf("piston_ring", 3), _vf("pin")],
     "out": _vp("piston")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_vf("casing"), _vf("impeller"), _it("Steel Shaft"),
                _it("Mechanical Seal"), _it("Ball Bearing", 2),
                _vp("motor")],
     "out": _vp("piston")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_vf("channel", 2), _vf("rollers", 2),
                _it("Steel Shaft", 2), _it("Ball Bearing", 4),
                _vf("pulley", 2), _vf("gear"), _vp("motor")],
     "out": _vp("conveyor")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Molded Housing"), _it("Contact Tip", 2),
                _vf("busbar", 2), _vf("winding", 4), _it("Solid Core"),
                _vf("plate", 2), _it("Steel Spring")],
     "out": _vp("contactor")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_vf("wire"), _it("Ceramic Tube"), _it("Quartz Dust"),
                _it("Brass Ring", 2)],
     "out": _vp("fuse")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Contact Pin", 2), _vf("casing"),
                _it("Molded Housing")],
     "out": _vp("connector")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Silicon Die"), _vf("frame"), _vf("wire"),
                _it("Molding Compound"), _vf("casing")],
     "out": _vp("chip")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Stainless Steel Probe"), _vp("chip"),
                _vp("connector"), _it("Resin")],
     "out": _it("Level Sensor")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Stainless Steel Flow Tube"), _vf("winding", 4),
                _it("Platinum Foil", 2), _vp("chip"), _vp("connector")],
     "out": _it("Flow Meter")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("Chromel 1x Wire"), _it("Alumel 1x Wire"),
                _it("Stainless Steel Sheath"), _it("Magnesium Oxide Dust"),
                _vp("connector")],
     "out": _it("Thermocouple")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_it("LED Die"), _it("Aluminium Frame"), _it("Gold 1x Wire"),
                _it("Aluminium Lens"), _it("Molding Compound"),
                _vp("chip")],
     "out": _vp("emitter")},
    {"machine": "assembler", "mode": 1,
     "inputs": [_it("Piezo Disc"), _it("Molded Housing")],
     "out": _vp("emitter")},
    {"machine": "assembler", "mode": 0,
     "inputs": [_vf("winding", 16), _it("Solid Core"), _it("Resin", 2),
                _vp("chip"), _vf("busbar")],
     "out": _vp("field_generator")},
    {"machine": "assembler", "mode": 1,
     "inputs": [_it("NbTi 1x Wire", 8), _it("Solid Core"),
                _it("Resin", 2), _vp("chip"), _vf("busbar"),
                _it("Cryostat"), _it("Ceramic Fibre Insulation", 2),
                _fl("helium", 200)],
     "out": _vp("field_generator")},
]

CRAFTING_RELATIONS = [
    {"machine": "crafting_table",
     "inputs": [_it("SMC Core"), _it("Tin Winding", 6), _it("Tin Cage"),
                _it("Steel Shaft"), _it("Cast Iron Housing"),
                _it("Ball Bearing", 2), _it("Resin")],
     "out": _it("ULV Electric Motor")},
    {"machine": "crafting_table",
     "inputs": [_it("SMC Core"), _it("Tin Winding", 6),
                _it("Neodymium Magnet", 2), _it("Steel Shaft"),
                _it("Cast Iron Housing"), _it("Ball Bearing", 2),
                _it("Resin")],
     "out": _it("ULV Electric Motor")},
    {"machine": "crafting_table",
     "inputs": [_it("Tin Barrel"), _it("Tin Piston Rod"),
                _it("Tin Piston Head"), _it("Tin Base Cap"),
                _it("Tin Gland"), _it("Lip Seal", 2)],
     "out": _it("ULV Electric Piston")},
    {"machine": "crafting_table",
     "inputs": [_it("Tin Piston Body"), _it("Tin Piston Ring", 3),
                _it("Tin Pin")],
     "out": _it("ULV Electric Piston")},
    {"machine": "crafting_table",
     "inputs": [_it("Tin Casing"), _it("Tin Impeller"),
                _it("Steel Shaft"), _it("Mechanical Seal"),
                _it("Ball Bearing", 2), _it("ULV Electric Motor")],
     "out": _it("ULV Electric Pump")},
    {"machine": "crafting_table",
     "inputs": [_it("Tin Channel", 2), _it("Tin Rollers", 2),
                _it("Steel Shaft", 2), _it("Ball Bearing", 4),
                _it("Tin Pulley", 2), _it("Tin Gear"),
                _it("ULV Electric Motor")],
     "out": _it("ULV Conveyor Module")},
    {"machine": "crafting_table",
     "inputs": [_it("Molded Housing"), _it("Contact Tip", 2),
                _it("Tin Busbar", 2), _it("Tin Winding", 4),
                _it("Solid Core"), _it("Tin Plate", 2),
                _it("Steel Spring")],
     "out": _it("ULV Contactor")},
    {"machine": "crafting_table",
     "inputs": [_it("Tin 1x Wire"), _it("Ceramic Tube"),
                _it("Quartz Dust"), _it("Brass Ring", 2)],
     "out": _it("ULV Fuse")},
    {"machine": "crafting_table",
     "inputs": [_it("Contact Pin", 2), _it("Tin Casing"),
                _it("Molded Housing")],
     "out": _it("ULV Connector")},
    {"machine": "crafting_table",
     "inputs": [_it("Silicon Die"), _it("Tin Frame"),
                _it("Tin 1x Wire"), _it("Molding Compound"),
                _it("Tin Casing")],
     "out": _it("ULV Chip")},
    {"machine": "crafting_table",
     "inputs": [_it("Stainless Steel Probe"), _it("ULV Chip"),
                _it("ULV Connector"), _it("Resin")],
     "out": _it("Level Sensor")},
    {"machine": "crafting_table",
     "inputs": [_it("Stainless Steel Flow Tube"), _it("Tin Winding", 4),
                _it("Platinum Foil", 2), _it("ULV Chip"),
                _it("ULV Connector")],
     "out": _it("Flow Meter")},
    {"machine": "crafting_table",
     "inputs": [_it("Chromel 1x Wire"), _it("Alumel 1x Wire"),
                _it("Stainless Steel Sheath"),
                _it("Magnesium Oxide Dust"), _it("ULV Connector")],
     "out": _it("Thermocouple")},
    {"machine": "crafting_table",
     "inputs": [_it("LED Die"), _it("Aluminium Frame"),
                _it("Gold 1x Wire"), _it("Aluminium Lens"),
                _it("Molding Compound"), _it("ULV Chip")],
     "out": _it("ULV Emitter")},
    {"machine": "crafting_table",
     "inputs": [_it("Piezo Disc"), _it("Molded Housing")],
     "out": _it("ULV Emitter")},
    {"machine": "crafting_table",
     "inputs": [_it("Tin Winding", 16), _it("Solid Core"),
                _it("Resin", 2), _it("ULV Chip"), _it("Tin Busbar")],
     "out": _it("ULV Field Generator")},
    {"machine": "crafting_table",
     "inputs": [_it("NbTi 1x Wire", 8), _it("Solid Core"),
                _it("Resin", 2), _it("ULV Chip"), _it("Tin Busbar"),
                _it("Cryostat"), _it("Ceramic Fibre Insulation", 2),
                _fl("helium", 200)],
     "out": _it("ULV Field Generator")},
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
