# Providence - agent instructions
C voxel game built on raylib. Keep these rules for every task.

## Build and verify

- Build: `./nob`
- Run one or more tests: `./nob -t <name>` (name is the file without `test_` and `.c`)
- Data check: `./nob -c` compares against `data_check_baseline.txt`; it must match unless the task intentionally changes data.
- After an intentional data change: `./nob -c --update-baseline` refreshes the baseline.
- Skip comparison with `./nob -c --no-baseline`; filtered checks (`-W...`, `--machines`, etc.) skip it automatically.
- Recipe/world dump: `./nob -d` (writes `build/game_dump.json`)
- After code changes: build, run the tests that touch what you changed, fix warnings. Do not leave a broken build.

## Dev loop tools
- Fast correctness check: `./nob -c -Wcontent` (skips orphan/no-producer scans). Any category can be filtered with `-W<cat>` / `-Wno-<cat>`; `-error` / `-warnings` only change output.
- Look up a registry entry: `./nob --query item|fluid|machine|block|recipe <name>`.
- Recipe lookup: `./nob --find <name>` / `./nob --find-use <name>`.
- Multiblock pattern preview: `./nob --dump-multiblock <machine-or-block>`.
- Chain check: `./nob -c --check-chain <tier> <target>`; full dump: `./nob -d`.

## User Questions
- If asked a question as in 'How should we do X' dont write any code and simply answer the question unless explicity told otherwise.

## Ask when unsure
- If you do not fully understand what the user means, ask a short clarifying question before writing code. Do not guess at the intent.
- Unless explicitly instructed, do not add new recipes or "fix" existing recipes. Only touch recipe content the task names.


## Never hardcode what the engine can generalize
- Before adding a hook, callback or special case for one block/machine/item, check whether the call site can already do it generically with existing capabilities (`ItemCapability`, `FluidCapability`, `EnergyCapability`, tags, `World_BlockBoxes`, ...).
- If every future block of that family would have to reimplement the same hook, generalize the call site instead. A per-block `onLoot` that each block reimplements is wrong; "loot any non-machine block's item capability" is right.
- No magic names, coordinates, ids or one-off `if (strcmp(name, "..."))` branches in engine code. Content differences belong in content modules or data files.

## Where code goes

- Feature code stays in that feature's file: conduit logic in `src/conduits.c`, machine logic in the machine's file. Do not spread one feature across new files.
- Only genuinely reusable infrastructure goes into shared files (`src/game.c`, `include/gui.h`, `src/ui/gui_screen.c`, `src/capability.c`, ...). If you touch a shared file, the change must be useful to more than the one feature.
- Machine GUIs are built by the machine's own content module (`buildGuiSlots`/`buildGuiExtras` in `src/machines/*.c`), not in `src/ui/`.
- Recipe content lives in `src/recipes/*.c` as `RECIPE_MODULE`s. Machine-specific behavior belongs in content modules, engine behavior in `src/`.
- Console commands go through the existing command table in `src/commands.c`.
- Do not create new files when an existing file fits. Do not create documentation files unless asked.

## Recipes and content

- Prefer the material template helpers over manual loops: `Recipes_ForEachMaterial(...)` for plain recipes, `Recipes_ForEachMaterialDo(...)` when a callback is needed (shaped recipes, multiple recipes per material, per-material tiers). Do not hand-roll `MATERIALS_FOR_EACH` in recipe modules.
- Template tokens: `%{form}` expands a material form name, `%{@material}` the raw material id.
- Fix recipe conflicts with real content fixes (different inputs, modes, shaped patterns) instead of loosening the check.
- Data problems should be reported as errors, not warnings, once you have decided they matter.
- Before writing a recipe: resolve every item/fluid name against the registry (`./nob -d` writes `build/game_dump.json`) - never invent names. Check the ingredient tier against the recipe tier, the machine's slot/tank counts, and whether that machine already has a recipe with the same inputs (`recipe-shadowed`).
- No filler recipes: each one must model a justified process step with real inputs and outputs, not just "two dusts make a third".
- After a recipe batch: run `./nob -c`, diff the dump, and report the per-category delta. `./nob -c --loose` reports without failing for inspection.

## Content API (use it, do not hand-roll it)

- Inventory stacks: `Inv_Count`, `Inv_Take`, `Inv_Add` (`include/items.h`).
- Item use rules: `Item_RegisterUseRuleNamed`, `...Kind`, `...Fluid` instead of writing a matcher function.
- Item GUIs: `Gui_Open` for a standard screen and `Gui_OpenItemContainer` for item-instance containers (`include/gui.h`); append the main inventory yourself when you add slots first.
- Filter slots (item or fluid, with whitelist/blacklist): `Gui_AddFilterGrid` in the GUI, `World_FilterGet/Set/Allows`, `World_FilterModeGet/Set` and `Block_FilterSlotKey` for storage. Never hardcode `"filter0"` keys.
- Connectable face modes: `World_FaceMode/FaceOff/SetFaceMode/CycleFaceMode` - do not do `1 << (int)face` bit math in content.
- Face-plane fills (wands, hammers): `World_ForEachFacePlane`.
- Fluid movement: `FluidCap_DrainInto`/`FluidCap_FillFrom`/`FluidCap_TransferOnSide`; item movement: `ItemCap_TransferOnSide`.
- New conduit types: `ConduitDef` + `Conduit_Register` in `src/conduits.c` (like `CableDef`/`Cable_Register`). Registration fills standard block fields.
- `Connectable_Register` already defaults solid, transparent, hardness, drop, slot texture and tick-on-place for connectable blocks.
- Recipe modules run at `MODULE_PRIO_RECIPE_CONTENT`, after machine content, so they may inspect the machine registry.

## Style

- Match the surrounding code: C11, raylib types, 2-space indent, `snake_case`/`PascalCase` as used locally.
- No comments in code unless asked.
- No emojis unless asked.
- Prefer small direct code over abstractions; no dead code, no unused helpers, no speculative generality.
- Check return values of anything that can fail (world/capability/gui calls).

## Testing
- Tests are headless executables in `tests/`. Each test defines its own machines/items with `REGISTER_MACHINE`/`Item_Register` so it does not depend on content that may change.
- When you change behavior, extend the existing test for that area (or add one) and run it.
- For UI logic, test the slot/click functions directly instead of only drawing code.
- **Do not** write test cases that only test a single isolated concept.
- **Do not** hardcode game machines in tests. If a test requires a machine, construct/instantiate it dynamically on the spot (using factories or builders rather than fixed fixtures).

## Git

- Never commit unless explicitly asked.
- Leave unrelated working-tree changes alone; stage only what the task touched.
- Commit messages: short imperative, matching the existing history.
