#!/usr/bin/env python3
"""Generate a simple machine registration .c file in src/machines/.

Usage:
    python3 tools/gen_machine.py <name> [item_inputs] [item_outputs]
        [fluid_inputs] [fluid_outputs] [default_time] [min_tier]
        [--overlay PATH] [--outdir DIR] [--force] [--dry-run]

Defaults: 1 item input, 1 item output, 1 fluid input, 1 fluid output,
default_time 120, min_tier ulv. <name> is the lowercase machine name
(e.g. digester, fluid_extractor); the file is <name>.c.
"""

import argparse
import os
import re
import sys

TIERS = [
    "ulv", "lv", "mv", "hv", "ev", "iv", "luv", "zpm",
    "uv", "uhv", "uev", "uiv", "umv", "uxv", "opv", "max",
]


def parse_args(argv):
    p = argparse.ArgumentParser(
        description="Generate a machine .c file (SimpleMachineDef).")
    p.add_argument("name", help="lowercase machine name, e.g. digester")
    p.add_argument("item_inputs", type=int, nargs="?", default=1)
    p.add_argument("item_outputs", type=int, nargs="?", default=1)
    p.add_argument("fluid_inputs", type=int, nargs="?", default=1)
    p.add_argument("fluid_outputs", type=int, nargs="?", default=1)
    p.add_argument("default_time", type=int, nargs="?", default=120)
    p.add_argument("min_tier", nargs="?", default="ulv",
                   help="starting tier: " + ", ".join(TIERS))
    p.add_argument("--overlay", default=None,
                   help="overlay texture path (default: "
                        "assets/block/machines/<name>_overlay.png)")
    p.add_argument("--outdir", default="src/machines")
    p.add_argument("--force", action="store_true",
                   help="overwrite existing file")
    p.add_argument("--dry-run", action="store_true",
                   help="print generated code instead of writing it")
    return p.parse_args(argv)


def main(argv):
    args = parse_args(argv)

    snake = args.name.lower().replace("-", "_")
    if not re.fullmatch(r"[a-z][a-z0-9_]*", snake) or "__" in snake \
            or snake.endswith("_"):
        sys.exit(f"error: name must be lowercase snake_case, got {args.name!r}")
    words = snake.split("_")

    for label, value in (("item_inputs", args.item_inputs),
                         ("item_outputs", args.item_outputs),
                         ("fluid_inputs", args.fluid_inputs),
                         ("fluid_outputs", args.fluid_outputs),
                         ("default_time", args.default_time)):
        if value < 0:
            sys.exit(f"error: {label} must be >= 0, got {value}")

    tier = args.min_tier.lower()
    if tier.startswith("volt_"):
        tier = tier[len("volt_"):]
    if tier not in TIERS:
        sys.exit(f"error: unknown tier {args.min_tier!r} "
                 f"(valid: {', '.join(TIERS)})")

    prefix = snake.upper()
    base_name = " ".join(w.capitalize() for w in words)
    init_fn = "".join(w.capitalize() for w in words) + "Init"
    overlay = args.overlay or f"assets/block/machines/{snake}_overlay.png"

    def slot_macro(kind, i, count):
        return f"{prefix}_{kind}_SLOT" if count == 1 else f"{prefix}_{kind}{i}_SLOT"

    n_in, n_out = args.item_inputs, args.item_outputs
    slot_count = n_in + n_out

    defines = []
    slot_entries = []
    idx = 0
    for i in range(n_in):
        macro = slot_macro("IN", i, n_in)
        defines.append(f"#define {macro} {idx}")
        slot_entries.append(
            f"    [{macro}] = {{.role = MACHINE_SLOT_INPUT}},")
        idx += 1
    for i in range(n_out):
        macro = slot_macro("OUT", i, n_out)
        defines.append(f"#define {macro} {idx}")
        slot_entries.append(
            f"    [{macro}] = {{.role = MACHINE_SLOT_OUTPUT, .takeOnly = true}},")
        idx += 1
    defines.append(f'#define {prefix}_RECIPE_ID "{snake}"')

    lines = [
        '#include "machines.h"',
        '#include "machine_tiers.h"',
        '#include "module_init.h"',
        '#include "energy_tier.h"',
        "#include <stdbool.h>",
        "#include <stdint.h>",
        "",
    ]
    lines += defines
    lines.append("")
    lines.append(f"static MachineSlot slots[{slot_count + 1}] = {{")
    lines += slot_entries
    lines.append("};")
    lines.append("")
    lines.append(f"static void {init_fn}(void) {{")
    lines.append("  static SimpleMachineDef def = {")
    lines.append(f'      .baseName = "{base_name}",')
    lines.append(f'      .overlayTex = "{overlay}",')
    lines.append(f"      .recipeId = {prefix}_RECIPE_ID,")
    lines.append(f"      .minTier = VOLT_{tier.upper()},")
    lines.append("      .slots = slots,")
    lines.append(f"      .slotCount = {slot_count},")
    lines.append(f"      .inputSlots = {n_in},")
    lines.append(f"      .outputSlots = {n_out},")
    fluid_total = args.fluid_inputs + args.fluid_outputs
    lines.append(f"      .fluidTankCount = {fluid_total},")
    if fluid_total > 0:
        lines.append("      .fluidTanks =")
        lines.append("          {")
        tank_idx = 0
        for _ in range(args.fluid_inputs):
            lines.append(f"              [{tank_idx}] = {{.input = true}},")
            tank_idx += 1
        for _ in range(args.fluid_outputs):
            lines.append(f"              [{tank_idx}] = {{.output = true}},")
            tank_idx += 1
        lines.append("          },")
    lines.append(f"      .defaultTime = {args.default_time},")
    lines.append("  };")
    lines.append("  Machine_RegisterSimple(&def);")
    lines.append("}")
    lines.append("")
    lines.append(f"REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, {init_fn});")
    lines.append("")

    code = "\n".join(lines)
    if args.dry_run:
        sys.stdout.write(code)
        return 0

    os.makedirs(args.outdir, exist_ok=True)
    path = os.path.join(args.outdir, f"{snake}.c")
    if os.path.exists(path) and not args.force:
        sys.exit(f"error: {path} already exists (use --force to overwrite)")
    with open(path, "w") as f:
        f.write(code)
    print(f"wrote {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
