#!/usr/bin/env python3
import json
import sys


def load_rows(path):
    with open(path, encoding="utf-8") as f:
        data = json.load(f)
    if isinstance(data, dict):
        for value in data.values():
            if isinstance(value, list):
                return value
        return []
    return data


def get(row, key, default=""):
    value = row.get(key)
    if value is None:
        return default
    return value.strip()


def optional(value):
    value = (value or "").strip()
    if value.lower() in ("", "none", "n/a", "-"):
        return ""
    return value


def split_list(value):
    return [part.strip() for part in (value or "").split(";") if part.strip()]


def parse_weighted(value, sep=":"):
    out = []
    for part in split_list(value):
        if sep in part:
            name, _, num = part.rpartition(sep)
            try:
                out.append((name.strip(), float(num)))
            except ValueError:
                print(f"WARN: unparsable entry '{part}' in '{value}'",
                      file=sys.stderr)
                continue
        else:
            out.append((part, 0.0))
    return out


def offset_tier(tier_index, offset, tier_names):
    if not tier_names:
        return "LV"
    return tier_names[min(max(tier_index, 0) + offset, len(tier_names) - 1)]
