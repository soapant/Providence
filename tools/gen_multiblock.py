#!/usr/bin/env python3
"""Generate a multiblock controller .c file in src/multiblocks/.

Usage:
    python3 tools/gen_multiblock.py <name> <casing> [item_inputs]
        [item_outputs] [fluid_inputs] [fluid_outputs] [default_time]
        [min_tier] [size]

Same inputs as the old gen_machine tool, with the casing name after <name>
and an optional cube size at the end (default 3 = 3x3x3).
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
        description="Generate a multiblock controller .c file.")
    p.add_argument("name", help="lowercase machine name, e.g. distillation_tower")
    p.add_argument("casing", help="casing block name")
    p.add_argument("item_inputs", type=int, nargs="?", default=1)
    p.add_argument("item_outputs", type=int, nargs="?", default=1)
    p.add_argument("fluid_inputs", type=int, nargs="?", default=1)
    p.add_argument("fluid_outputs", type=int, nargs="?", default=1)
    p.add_argument("default_time", type=int, nargs="?", default=120)
    p.add_argument("min_tier", nargs="?", default="ulv",
                   help="starting tier: " + ", ".join(TIERS))
    p.add_argument("size", type=int, nargs="?", default=3,
                   help="cube size, e.g. 3 for 3x3x3 (default 3)")
    p.add_argument("--overlay", default=None,
                   help="overlay texture path (default: "
                        "assets/block/machines/<name>_overlay.png)")
    p.add_argument("--outdir", default="src/multiblocks")
    p.add_argument("--force", action="store_true",
                   help="overwrite existing file")
    p.add_argument("--dry-run", action="store_true",
                   help="print generated code instead of writing it")
    return p.parse_args(argv)


def c_str(text):
    return str(text).replace("\\", "\\\\").replace('"', '\\"')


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
    if args.size < 2:
        sys.exit(f"error: size must be >= 2, got {args.size}")

    tier = args.min_tier.lower()
    if tier.startswith("volt_"):
        tier = tier[len("volt_"):]
    if tier not in TIERS:
        sys.exit(f"error: unknown tier {args.min_tier!r} "
                 f"(valid: {', '.join(TIERS)})")

    prefix = snake.upper()
    base_name = " ".join(w.capitalize() for w in words)
    init_fn = "".join(w.capitalize() for w in words) + "Init"
    tick_fn = "".join(w.capitalize() for w in words) + "Tick"
    overlay = args.overlay or f"assets/block/machines/{snake}_overlay.png"

    size = args.size
    mx, my, mz = size // 2, size // 2, size - 1
    layers = []
    for y in range(size):
        rows = []
        for z in range(size):
            row = []
            for x in range(size):
                shell = x in (0, size - 1) or z in (0, size - 1) or \
                    y in (0, size - 1)
                if not shell:
                    row.append(" ")
                elif (x, y, z) == (mx, my, mz):
                    row.append("M")
                else:
                    row.append("C")
            rows.append("".join(row))
        layers.append(rows)

    lines = [
        '#include "block.h"',
        '#include "energy_tier.h"',
        '#include "gui.h"',
        '#include "machines.h"',
        '#include "module_init.h"',
        '#include "multiblock.h"',
        "#include <stdint.h>",
        "",
        f'#define {prefix}_RECIPE_ID "{snake}"',
        "",
    ]

    slot_count = args.item_inputs + args.item_outputs
    lines.append(f"static MachineSlot {snake}Slots[] = {{")
    for _ in range(args.item_inputs):
        lines.append("    MACHINE_SLOT_IN,")
    for _ in range(args.item_outputs):
        lines.append("    MACHINE_SLOT_OUT,")
    lines.append("    MACHINE_SLOT_END,")
    lines.append("};")
    lines.append("")
    lines.append(f"static const char *const {snake}Layers[][{size}] = {{")
    for rows in layers:
        lines.append("    {" + ", ".join(f'"{r}"' for r in rows) + "},")
    lines.append("};")
    lines.append("")
    lines.append(f"static const MbLegendEntry {snake}Legend[] = {{")
    lines.append(f'    MB_MAP(\'C\', .name = "{c_str(args.casing)}"),')
    lines.append(f'    MB_MAP(\'M\', .name = "{c_str(base_name)}", '
                 ".controller = true),")
    lines.append("};")
    lines.append("")
    lines.append(f"static Multiblock {snake}Patterns[1];")
    lines.append(f"static MultiblockSet {snake}Set = {{{snake}Patterns, 1}};")
    lines.append("")
    lines.append(f"static void {tick_fn}(MachineContext *ctx) {{")
    lines.append(f"  Machine_ProcessRecipe(ctx, -1, NULL, {args.default_time});")
    lines.append("}")
    lines.append("")
    lines.append(f"static MachineDef {snake}Def = {{")
    lines.append(f'    .id = "{snake}",')
    lines.append(f'    .name = "{c_str(base_name)}",')
    lines.append(f"    .inputSlots = {args.item_inputs},")
    lines.append(f"    .outputSlots = {args.item_outputs},")
    lines.append(f"    .slotCount = {slot_count},")
    lines.append(f"    .slots = {snake}Slots,")
    lines.append("    .kind = MACHINE_KIND_EU_CONSUMER,")
    lines.append(f"    .voltageTier = VOLT_{tier.upper()},")
    lines.append(f"    .multiblock = &{snake}Set,")
    lines.append(f"    .recipeId = {prefix}_RECIPE_ID,")
    lines.append(f"    .defaultTime = {args.default_time},")
    lines.append(f"    .tickFn = {tick_fn},")
    lines.append("    .onDraw = Gui_DrawMultiblockControllerInfo,")
    lines.append("    .noRecipeOverlay = true,")
    lines.append("};")
    lines.append("")
    lines.append(f"static void {init_fn}(void) {{")
    lines.append(f"  if (!MB_FROM_LAYERS({snake}Layers, {snake}Legend,")
    lines.append(f"                      &{snake}Patterns[0]))")
    lines.append("    return;")
    lines.append("  BlockDef b = {0};")
    lines.append(f'  b.name = "{c_str(base_name)}";')
    lines.append(f'  b.casingBlock = "{c_str(args.casing)}";')
    lines.append(f'  b.overlayTex = "{c_str(overlay)}";')
    lines.append("  b.solid = true;")
    lines.append(f"  b.minTier = VOLT_{tier.upper()};")
    lines.append(f'  b.drop = "{c_str(base_name)}";')
    lines.append("  b.onInteract = MachineInteractDefault;")
    lines.append(f"  Machine_RegisterBlock(&{snake}Def, &b, NULL);")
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
