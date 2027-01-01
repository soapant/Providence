# Recipes

Recipes live in `src/recipes/*.c` as `RECIPE_MODULE` blocks.

## Basic format

```c
#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(MyRecipes, "assembler", VOLT_LV) {
  recipe("1 Steel Plate + 2 Copper Wire -> 1 Widget | 10s");
}
```

- `RECIPE_MODULE(Name, machine_id, tier)` registers recipes for a machine/tier.
- Syntax: `<inputs> -> <outputs> [| options]`
  - Separate ingredients with `+` (`1 Steel Plate` + `1000 mB Water`).
  - Output chances use `@30%` (e.g., `1 Brucite Dust @30%`).
  - Options after `|` include duration (`10s`, `200t`), `mode:<n>`, and `voltage:<tier>`.
- **Helpers:** `recipe(...)` uses the module tier, `recipe_tier(tier, ...)` overrides it, and `recipe_tier_scoped(tier, tech, ...)` decouples voltage tier from the tech gate—so `recipe_tier_scoped(VOLT_LV, VOLT_MV, ...)` is an LV recipe unlocked at MV.

## Material templates

Use the template helpers instead of manual `MATERIALS_FOR_EACH` loops:

- `Recipes_ForEachMaterial(filter, "1 %{dust} -> 1 %{ingot} | 5s")` for 1:1 recipes.
- `Recipes_ForEachMaterialDo(filter, cb, user)` when you need a callback.
- Tokens: `%{form}` expands a material form; `%{@material}` expands the raw material ID.

## Checking & verifying

Before opening a PR:

- **Verify exact item/fluid names** with `./nob --query item|fluid|machine|block|recipe <name>` (or `./nob -d` to dump `build/game_dump.json`).
- **Avoid conflicts:** match ingredient tiers to the machine's slot/tank counts, and don't shadow existing recipes with identical inputs.
- **Keep recipes human-designed**—no AI-generated or filler chains.

```sh
./nob -c -Wcontent   # fast content check
./nob -c             # full check against data_check_baseline.txt
./nob -c -error      # only check for errors(warnings skipped)
./nob --find <name>
./nob --find-use <name>
```

If an intentional recipe change shifts the baseline, run `./nob -c --update-baseline`.
