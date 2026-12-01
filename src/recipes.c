#include "recipes.h"
#include <string.h>

static Recipe recipes[MAX_RECIPES];
static int recipeCount;

void Recipes_Init(void) {
    recipeCount = 0;
    memset(recipes, 0, sizeof(recipes));

    Recipe r = { 0 };
    r.machine = RECIPE_MACHINE_CRAFTING_TABLE;
    r.shaped = false;

    r.reqs[0] = (ItemStack){ ITEM_BLOCK_OAK_LOG, 1 };
    r.result = (ItemStack){ ITEM_BLOCK_PLANKS_OAK, 4 };
    Recipes_Register(r);

    memset(&r, 0, sizeof(r));
    r.machine = RECIPE_MACHINE_CRAFTING_TABLE;
    r.reqs[0] = (ItemStack){ ITEM_BLOCK_PLANKS_OAK, 2 };
    r.result = (ItemStack){ ITEM_STICK, 4 };
    Recipes_Register(r);

    memset(&r, 0, sizeof(r));
    r.machine = RECIPE_MACHINE_CRAFTING_TABLE;
    r.reqs[0] = (ItemStack){ ITEM_BLOCK_OAK_LEAVES, 1 };
    r.result = (ItemStack){ ITEM_STICK, 1 };
    Recipes_Register(r);

    memset(&r, 0, sizeof(r));
    r.machine = RECIPE_MACHINE_CRAFTING_TABLE;
    r.reqs[0] = (ItemStack){ ITEM_BLOCK_GRASS, 1 };
    r.result = (ItemStack){ ITEM_BLOCK_DIRT, 4 };
    Recipes_Register(r);

    memset(&r, 0, sizeof(r));
    r.machine = RECIPE_MACHINE_CRAFTING_TABLE;
    r.shaped = true;
    r.reqs[0] = (ItemStack){ ITEM_BLOCK_PLANKS_OAK, 1 };
    r.reqs[3] = (ItemStack){ ITEM_BLOCK_PLANKS_OAK, 1 };
    r.result = (ItemStack){ ITEM_STICK, 4 };
    Recipes_Register(r);

    memset(&r, 0, sizeof(r));
    r.machine = RECIPE_MACHINE_FURNACE;
    r.reqs[0] = (ItemStack){ ITEM_BLOCK_SAND, 1 };
    r.result = (ItemStack){ ITEM_BLOCK_GLASS, 1 };
    Recipes_Register(r);
}

void Recipes_Register(Recipe recipe) {
    if (recipeCount < MAX_RECIPES) recipes[recipeCount++] = recipe;
}

int Recipes_Count(void) {
    return recipeCount;
}

const Recipe *Recipes_Get(int index) {
    if (index < 0 || index >= recipeCount) return NULL;
    return &recipes[index];
}

const Recipe *Recipes_MatchShaped(RecipeMachine machine, const ItemStack grid[9]) {
    for (int i = 0; i < recipeCount; i++) {
        const Recipe *r = &recipes[i];
        if (!r->shaped || r->machine != machine) continue;
        bool ok = true;
        for (int c = 0; c < 9; c++) {
            bool reqEmpty = r->reqs[c].count == 0;
            bool gridEmpty = grid[c].count == 0;
            if (reqEmpty != gridEmpty) { ok = false; break; }
            if (!reqEmpty && grid[c].id != r->reqs[c].id) { ok = false; break; }
        }
        if (ok) return r;
    }
    return NULL;
}

const Recipe *Recipes_MatchShapeless(RecipeMachine machine, const ItemStack grid[9]) {
    for (int i = 0; i < recipeCount; i++) {
        const Recipe *r = &recipes[i];
        if (r->shaped || r->machine != machine) continue;

        bool foreign = false;
        for (int g = 0; g < 9 && !foreign; g++) {
            if (grid[g].count == 0) continue;
            bool found = false;
            for (int j = 0; j < 9; j++) {
                if (r->reqs[j].count > 0 && grid[g].id == r->reqs[j].id) { found = true; break; }
            }
            if (!found) foreign = true;
        }
        if (foreign) continue;

        bool ok = true;
        bool checked[9] = { 0 };
        for (int j = 0; j < 9; j++) {
            if (r->reqs[j].count == 0 || checked[j]) continue;
            int need = 0, have = 0;
            for (int k = 0; k < 9; k++) {
                if (r->reqs[k].id == r->reqs[j].id) { need += r->reqs[k].count; checked[k] = true; }
            }
            for (int g = 0; g < 9; g++) {
                if (grid[g].id == r->reqs[j].id) have += grid[g].count;
            }
            if (have != need) { ok = false; break; }
        }
        if (ok) return r;
    }
    return NULL;
}

const Recipe *Recipes_Match(RecipeMachine machine, const ItemStack grid[9]) {
    const Recipe *r = Recipes_MatchShaped(machine, grid);
    if (r != NULL) return r;
    return Recipes_MatchShapeless(machine, grid);
}
