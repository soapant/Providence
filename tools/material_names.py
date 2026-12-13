#!/usr/bin/env python3
"""Shared material naming helpers for the data generators."""

from material_data import load_rows


FORM_NAMES = {
    "concentrated": "Concentrated {c}",
    "crushed": "Crushed {c}",
    "crushed_purified": "Purified Crushed {c}",
    "crushed_refined": "Refined Crushed {c}",
    "crystal": "{c} Crystal",
    "dust": "{c} Dust",
    "dust_impure": "Impure {c} Dust",
    "dust_pure": "Pure {c} Dust",
    "powder": "{c} Powder",
    "raw_ore": "Raw {c} Ore",
    "shard": "{c} Shard",
    "sludge": "{c} Sludge",
    "gear": "{c} Gear",
    "gear_small": "Small {c} Gear",
    "plate": "{c} Plate",
    "plate_double": "Double {c} Plate",
    "plate_dense": "Dense {c} Plate",
    "rod": "{c} Rod",
    "rod_long": "Long {c} Rod",
    "bolt": "{c} Bolt",
    "screw": "{c} Screw",
    "ring": "{c} Ring",
    "round": "{c} Round",
    "spring": "{c} Spring",
    "spring_small": "Small {c} Spring",
    "foil": "{c} Foil",
    "nugget": "{c} Nugget",
    "ingot": "{c} Ingot",
    "ingot_double": "Double {c} Ingot",
    "ingot_hot": "Hot {c} Ingot",
    "rotor": "{c} Rotor",
    "turbine_blade": "{c} Turbine Blade",
    "wire_fine": "Fine {c} Wire",
    "lens": "{c} Lens",
    "gem": "{c} Gem",
    "gem_chipped": "Chipped {c} Gem",
    "gem_flawed": "Flawed {c} Gem",
    "gem_flawless": "Flawless {c} Gem",
    "gem_exquisite": "Exquisite {c} Gem",
    "dust_small": "Small {c} Dust",
    "dust_tiny": "Tiny {c} Dust",
}


def load_flag_column(data_path, column):
    flags = set()
    for row in load_rows(data_path):
        name = (row.get("name") or "").strip()
        val = (row.get(column) or "").strip().lower()
        if name and val in ("yes", "true", "1"):
            flags.add(name)
    return flags


def load_colors(data_path):
    return [r["name"] for r in load_rows(data_path) if (r.get("name") or "").strip()]


def load_ore_flags(data_path):
    return load_flag_column(data_path, "hasOre")


def load_leach_flags(data_path):
    flags = set()
    for row in load_rows(data_path):
        name = (row.get("name") or "").strip()
        method = (row.get("concentration") or "").strip().lower()
        if name and method == "leach":
            flags.add(name)
    return flags


def load_crystal_flags(data_path):
    return load_flag_column(data_path, "hasCrystal")


def load_material_tiers(data_path):
    tiers = {}
    for row in load_rows(data_path):
        name = (row.get("name") or "").strip()
        tier = (row.get("maxTier") or "").strip()
        if name and tier:
            tiers[name] = tier
    return tiers


def color_display(name):
    if name == "nbti":
        return "NbTi"
    return " ".join(part.capitalize() for part in name.split("_") if part)


def form_display(form_key, color_name):
    c = color_display(color_name)
    tmpl = FORM_NAMES.get(form_key)
    if tmpl:
        return tmpl.format(c=c)
    return f"{c} {form_key.replace('_', ' ').title()}"
