#include "recipes.h"
#include "items.h"
#include "json.h"
#include <string.h>
#include <strings.h>

static Recipe recipes[MAX_RECIPES];
static int recipeCount;

void Recipes_Register(Recipe recipe) {
    if (recipeCount < MAX_RECIPES) recipes[recipeCount++] = recipe;
}

int Recipes_Count(void) { return recipeCount; }

const Recipe *Recipes_Get(int index) {
    if (index < 0 || index >= recipeCount) return NULL;
    return &recipes[index];
}

static RecipeMachine MachineFromName(const char *name) {
    if (name != NULL && (strcasecmp(name, "furnace") == 0)) return RECIPE_MACHINE_FURNACE;
    return RECIPE_MACHINE_CRAFTING_TABLE;
}

static ItemStack SlotFromJson(const Json *j) {
    ItemStack s = { 0, 0 };
    if (j == NULL || Json_IsNull(j)) return s;
    const char *item = Json_Str(Json_Get(j, "item"));
    if (item == NULL) return s;
    s.id = Item_FromName(item);
    s.count = (uint8_t)Json_Num(Json_Get(j, "count"), 1);
    if (s.count == 0) s.id = 0;
    return s;
}

void Recipes_LoadFile(const char *path) {
    recipeCount = 0;
    memset(recipes, 0, sizeof(recipes));

    Json *root = Json_ParseFile(path);
    if (root == NULL) return;

    const Json *arr = Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "recipes");
    int n = Json_Len(arr);
    for (int i = 0; i < n; i++) {
        const Json *j = Json_At(arr, i);
        if (j == NULL) continue;

        Recipe r;
        memset(&r, 0, sizeof(r));
        r.machine = MachineFromName(Json_Str(Json_Get(j, "machine")));
        r.shaped = Json_Bool(Json_Get(j, "shaped"), false);

        const Json *reqs = Json_Get(j, "reqs");
        int rn = Json_Len(reqs);
        for (int c = 0; c < 9 && c < rn; c++) r.reqs[c] = SlotFromJson(Json_At(reqs, c));

        r.result = SlotFromJson(Json_Get(j, "result"));
        Recipes_Register(r);
    }

    Json_Free(root);
}

void Recipes_Init(void) {
    recipeCount = 0;
    memset(recipes, 0, sizeof(recipes));
    Recipes_LoadFile("assets/recipes.json");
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
