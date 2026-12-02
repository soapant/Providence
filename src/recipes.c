#include "recipes.h"
#include "items.h"
#include "json.h"
#include "world.h"
#include <string.h>
#include <strings.h>

static Recipe recipes[MAX_RECIPES];
static int recipeCount;

static MachineDef machines[MAX_MACHINES];
static int machineCount;

void Recipes_Register(Recipe recipe) {
    if (recipeCount < MAX_RECIPES) recipes[recipeCount++] = recipe;
}

int Recipes_Count(void) { return recipeCount; }

const Recipe *Recipes_Get(int index) {
    if (index < 0 || index >= recipeCount) return NULL;
    return &recipes[index];
}

static void CopyMachineName(char *dst, size_t cap, const char *src) {
    if (src == NULL) src = RECIPE_MACHINE_CRAFTING_TABLE;
    strncpy(dst, src, cap - 1);
    dst[cap - 1] = 0;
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
        CopyMachineName(r.machine, sizeof(r.machine), Json_Str(Json_Get(j, "machine")));
        r.shaped = Json_Bool(Json_Get(j, "shaped"), false);
        r.time = (unsigned int)Json_Num(Json_Get(j, "time"), 0);

        const Json *reqs = Json_Get(j, "reqs");
        int rn = Json_Len(reqs);
        for (int c = 0; c < 9 && c < rn; c++) r.reqs[c] = SlotFromJson(Json_At(reqs, c));

        r.result = SlotFromJson(Json_Get(j, "result"));
        Recipes_Register(r);
    }

    Json_Free(root);
}

void Machines_Init(void) {
    MachineDef crafting = { 0 };
    CopyMachineName(crafting.id, sizeof(crafting.id), RECIPE_MACHINE_CRAFTING_TABLE);
    CopyMachineName(crafting.name, sizeof(crafting.name), "Crafting Table");
    crafting.inputSlots = 9;
    crafting.outputSlots = 1;
    Machine_Register(crafting);
}

void Recipes_Init(void) {
    recipeCount = 0;
    memset(recipes, 0, sizeof(recipes));
    Machines_Init();
    Recipes_LoadFile("assets/recipes.json");
}

bool Machine_Register(MachineDef def) {
    if (machineCount >= MAX_MACHINES) return false;
    machines[machineCount++] = def;
    return true;
}

const MachineSlot *Machine_Slot(const MachineDef *m, int slot) {
    if (m == NULL || slot < 0 || slot >= m->slotCount) return NULL;
    return &m->slots[slot];
}

struct BlockState *Machine_EnsureState(struct World *w, int x, int y, int z, const MachineDef *m) {
    if (m == NULL) return NULL;
    struct BlockState *st = World_EnsureBlockState(w, x, y, z);
    if (st == NULL) return NULL;
    BlockState_EnsureSlots(st, m->slotCount);
    return st;
}

ItemStack *Machine_StateSlot(struct BlockState *st, const MachineDef *m, int slot) {
    if (st == NULL || m == NULL || slot < 0 || slot >= m->slotCount) return NULL;
    return BlockState_Slot(st, slot);
}

bool Machine_SlotAccept(const MachineDef *m, int slot, ItemId id, uint8_t count) {
    if (id == ITEM_NONE || count == 0) return true;
    const MachineSlot *s = Machine_Slot(m, slot);
    if (s == NULL) return true;
    if (s->takeOnly) return false;
    if (s->role == MACHINE_SLOT_OUTPUT) return false;
    if (s->acceptTag != NULL && !Item_HasTag(id, s->acceptTag)) return false;
    if (s->accept != NULL && !s->accept(m, slot, id, count)) return false;
    return true;
}

const MachineDef *Machine_Find(const char *id) {
    if (id == NULL) return NULL;
    for (int i = 0; i < machineCount; i++)
        if (strcasecmp(machines[i].id, id) == 0) return &machines[i];
    return NULL;
}

int Machine_Count(void) { return machineCount; }

const MachineDef *Machine_Get(int index) {
    if (index < 0 || index >= machineCount) return NULL;
    return &machines[index];
}

const Recipe *Recipes_MatchShaped(const char *machine, const ItemStack grid[9]) {
    for (int i = 0; i < recipeCount; i++) {
        const Recipe *r = &recipes[i];
        if (!r->shaped || strcasecmp(r->machine, machine) != 0) continue;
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

const Recipe *Recipes_MatchShapeless(const char *machine, const ItemStack grid[9]) {
    for (int i = 0; i < recipeCount; i++) {
        const Recipe *r = &recipes[i];
        if (r->shaped || strcasecmp(r->machine, machine) != 0) continue;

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
            if (have < need) { ok = false; break; }
        }
        if (ok) return r;
    }
    return NULL;
}

const Recipe *Recipes_Match(const char *machine, const ItemStack grid[9]) {
    const Recipe *r = Recipes_MatchShaped(machine, grid);
    if (r != NULL) return r;
    return Recipes_MatchShapeless(machine, grid);
}

const Recipe *Recipes_MatchSlots(const char *machine, const ItemStack *slots, int slotCount) {
    ItemStack grid[9] = {0};
    if (slots != NULL) {
        int n = slotCount < 9 ? slotCount : 9;
        for (int i = 0; i < n; i++) grid[i] = slots[i];
    }
    return Recipes_Match(machine, grid);
}

static void ConsumeOne(ItemStack *s, int amount) {
    if (s->count <= (uint8_t)amount) { s->count = 0; s->id = 0; }
    else s->count = (uint8_t)(s->count - amount);
}

void Recipes_Consume(const Recipe *recipe, ItemStack grid[9]) {
    if (recipe == NULL) return;

    if (recipe->shaped) {
        for (int c = 0; c < 9; c++) {
            if (recipe->reqs[c].count > 0 && grid[c].count > 0)
                ConsumeOne(&grid[c], recipe->reqs[c].count);
        }
        return;
    }

    bool drained[9] = { 0 };
    for (int j = 0; j < 9; j++) {
        if (recipe->reqs[j].count == 0 || drained[j]) continue;
        ItemId id = recipe->reqs[j].id;
        int need = 0;
        for (int k = 0; k < 9; k++) {
            if (recipe->reqs[k].id == id && recipe->reqs[k].count > 0) { need += recipe->reqs[k].count; drained[k] = true; }
        }
        for (int g = 0; g < 9 && need > 0; g++) {
            if (grid[g].id != id || grid[g].count == 0) continue;
            int take = grid[g].count < need ? grid[g].count : need;
            ConsumeOne(&grid[g], take);
            need -= take;
        }
    }
}

void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots, int slotCount) {
    ItemStack grid[9] = {0};
    int n = (slots != NULL && slotCount < 9) ? slotCount : 9;
    if (slots != NULL) for (int i = 0; i < n; i++) grid[i] = slots[i];
    Recipes_Consume(recipe, grid);
    if (slots != NULL) for (int i = 0; i < n; i++) slots[i] = grid[i];
}
