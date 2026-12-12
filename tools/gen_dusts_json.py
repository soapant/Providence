#!/usr/bin/env python3
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import project_root, write_json
from material_names import color_display
from material_data import get, load_rows


def main():
    root = project_root()
    ap = argparse.ArgumentParser()
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--data", default=os.path.join(root, "core", "dust_data.json"))
    ap.add_argument("--out", default=os.path.join(root, "assets", "dusts.json"))
    ap.add_argument("--tex-dir", default=os.path.join(root, "assets", "item", "dusts"))
    args = ap.parse_args()

    items = []
    for row in load_rows(args.data):
        name = get(row, "name")
        if not name:
            continue
        display = f"{color_display(name)} Dust"
        icon = os.path.join(args.tex_dir, f"{name}_dust.png")
        items.append({
            "name": display,
            "displayName": display,
            "icon": os.path.relpath(icon, root).replace("\\", "/"),
            "maxStack": 64,
            "type": "material",
            "tags": "dust",
        })
    write_json(args.out, {"items": items})
    print(f"{args.out} ({len(items)} items)")


if __name__ == "__main__":
    main()
