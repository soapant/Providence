#!/usr/bin/env python3
"""Shared plumbing for the ore-processing recipe generators."""
import argparse
import hashlib
import json
import os

from common import cache_is_fresh, project_root, write_cache, write_json
from material_data import get, load_rows, offset_tier, optional, parse_weighted

TIER_YIELD = [1.0, 1.2, 1.4, 2.0, 2.5, 3.0, 4.0, 5.0, 6.0, 8.0, 10.0,
              12.0, 16.0, 20.0, 24.0, 32.0]


def stage_yield(tier_index, divisor):
    y = TIER_YIELD[min(tier_index, len(TIER_YIELD) - 1)]
    return max(1, int(y / divisor + 0.5))


def load_voltage_data(path):
    names = []
    indices = {}
    eus = {}
    for i, row in enumerate(load_rows(path)):
        name = get(row, "name")
        if not name:
            continue
        names.append(name)
        indices[name] = i
        eus[name] = int(float(optional(get(row, "eu_per_tick")) or 0))
    return names, indices, eus


def load_stage_offsets(path):
    offsets = {}
    for row in load_rows(path):
        machine = get(row, "machine")
        if machine:
            offsets[machine] = int(float(get(row, "offset") or 0))
    return offsets


def stage_tier(tier_name, machine, tier_names, offsets):
    index = tier_names.index(tier_name) if tier_name in tier_names else 0
    return offset_tier(index, offsets.get(machine, 0), tier_names)


def fluid_amount(base, tier_index, min_tier=1, mult=1):
    tier = max(tier_index, min_tier)
    return base * tier * mult


def energy(tier_name, eus, mult=1, overclock=None):
    e = {"type": "eu", "euPerTick": eus.get(tier_name, 2) * mult,
         "minTier": tier_name}
    if overclock is not None:
        e["overclock"] = overclock
    return e


def signature(paths, config):
    h = hashlib.sha256()
    for path in paths:
        if path and os.path.exists(path):
            with open(path, "rb") as f:
                h.update(f.read())
        h.update(b"\0")
    h.update(json.dumps(config, sort_keys=True).encode("utf-8"))
    return h.hexdigest()


def run_generator(config, out_path, cache_path, script_file, build):
    root = project_root()
    ap = argparse.ArgumentParser()
    ap.add_argument("--data", default=os.path.join(root, "core", "material_data.json"))
    ap.add_argument("--voltage-data", default=os.path.join(root, "core", "voltage_data.json"))
    ap.add_argument("--stage-data", default=os.path.join(root, "core", "stage_tiers.json"))
    ap.add_argument("--routes-json", default=os.path.join(root, "core", "ore_routes.json"))
    ap.add_argument("--out", default=out_path)
    ap.add_argument("--cache", default=cache_path)
    ap.add_argument("--force", action="store_true")
    args = ap.parse_args()

    sig = signature([args.data, args.voltage_data, args.stage_data,
                     args.routes_json, os.path.abspath(script_file)], config)
    if not args.force and cache_is_fresh(args.cache, sig):
        print(f"skip {args.out}")
        return

    tier_names, tier_indices, tier_eus = load_voltage_data(args.voltage_data)
    offsets = load_stage_offsets(args.stage_data)
    recipes = build(args, tier_names, tier_indices, tier_eus, offsets)
    write_json(args.out, {"recipes": recipes})
    write_cache(args.cache, {"sig": sig, "count": len(recipes)})
    print(f"{args.out} ({len(recipes)} recipes)")
