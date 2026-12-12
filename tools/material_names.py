#!/usr/bin/env python3
"""Shared material naming helpers for the data generators."""

import csv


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


def load_colors(csv_path):
    colors = []
    with open(csv_path, newline="") as f:
        r = csv.DictReader(f)
        for row in r:
            name = (row.get("name") or row.get("Name") or "").strip()
            if not name:
                continue
            colors.append(name)
    return colors


def load_ore_flags(csv_path):
    flags = set()
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            name = (row.get("name") or "").strip()
            val = (row.get("hasOre") or "").strip().lower()
            if name and val in ("yes", "true", "1"):
                flags.add(name)
    return flags


def load_leach_flags(csv_path):
    flags = set()
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            name = (row.get("name") or "").strip()
            method = (row.get("concentration") or "").strip().lower()
            if name and method == "leach":
                flags.add(name)
    return flags


def load_crystal_flags(csv_path):
    flags = set()
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            name = (row.get("name") or "").strip()
            val = (row.get("hasCrystal") or "").strip().lower()
            if name and val in ("yes", "true", "1"):
                flags.add(name)
    return flags


def load_material_tiers(csv_path):
    tiers = {}
    with open(csv_path, newline="") as f:
        for row in csv.DictReader(f):
            name = (row.get("name") or "").strip()
            tier = (row.get("maxTier") or "").strip()
            if name and tier:
                tiers[name] = tier
    return tiers


def color_display(name):
    return " ".join(part.capitalize() for part in name.split("_") if part)


def form_display(form_key, color_name):
    c = color_display(color_name)
    tmpl = FORM_NAMES.get(form_key)
    if tmpl:
        return tmpl.format(c=c)
    return f"{c} {form_key.replace('_', ' ').title()}"
