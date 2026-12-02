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

        const Json *inputs = Json_Get(j, "inputs");
        if (inputs == NULL) inputs = Json_Get(j, "reqs");
        int inN = Json_Len(inputs);
        for (int c = 0; c < RECIPE_MAX_INPUTS && c < inN; c++) r.inputs[c] = SlotFromJson(Json_At(inputs, c));

        const Json *outputs = Json_Get(j, "outputs");
        if (outputs != NULL && Json_Len(outputs) > 0) {
            int outN = Json_Len(outputs);
            for (int c = 0; c < RECIPE_MAX_OUTPUTS && c < outN; c++) r.outputs[c] = SlotFromJson(Json_At(outputs, c));
        } else {
            r.outputs[0] = SlotFromJson(Json_Get(j, "result"));
        }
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

static ItemStack InputAt(const ItemStack *inputs, int inputCount, int i) {
    if (inputs == NULL || i < 0 || i >= inputCount) return (ItemStack){0};
    return inputs[i];
}

const Recipe *Recipes_MatchShaped(const char *machine, const ItemStack *inputs, int inputCount) {
    for (int i = 0; i < recipeCount; i++) {
        const Recipe *r = &recipes[i];
        if (!r->shaped || strcasecmp(r->machine, machine) != 0) continue;
        bool ok = true;
        for (int c = 0; c < RECIPE_MAX_INPUTS; c++) {
            ItemStack in = InputAt(inputs, inputCount, c);
            bool reqEmpty = r->inputs[c].count == 0;
            bool gridEmpty = in.count == 0;
            if (reqEmpty != gridEmpty) { ok = false; break; }
            if (!reqEmpty && in.id != r->inputs[c].id) { ok = false; break; }
        }
        if (ok) return r;
    }
    return NULL;
}

const Recipe *Recipes_MatchShapeless(const char *machine, const ItemStack *inputs, int inputCount) {
    for (int i = 0; i < recipeCount; i++) {
        const Recipe *r = &recipes[i];
        if (r->shaped || strcasecmp(r->machine, machine) != 0) continue;

        bool foreign = false;
        for (int g = 0; g < inputCount && !foreign; g++) {
            ItemStack in = InputAt(inputs, inputCount, g);
            if (in.count == 0) continue;
            bool found = false;
            for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
                if (r->inputs[j].count > 0 && in.id == r->inputs[j].id) { found = true; break; }
            }
            if (!found) foreign = true;
        }
        if (foreign) continue;

        bool ok = true;
        bool checked[RECIPE_MAX_INPUTS] = { 0 };
        for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
            if (r->inputs[j].count == 0 || checked[j]) continue;
            int need = 0, have = 0;
            for (int k = 0; k < RECIPE_MAX_INPUTS; k++) {
                if (r->inputs[k].id == r->inputs[j].id) { need += r->inputs[k].count; checked[k] = true; }
            }
            for (int g = 0; g < inputCount; g++) {
                ItemStack in = InputAt(inputs, inputCount, g);
                if (in.id == r->inputs[j].id) have += in.count;
            }
            if (have < need) { ok = false; break; }
        }
        if (ok) return r;
    }
    return NULL;
}

const Recipe *Recipes_Match(const char *machine, const ItemStack *inputs, int inputCount) {
    const Recipe *r = Recipes_MatchShaped(machine, inputs, inputCount);
    if (r != NULL) return r;
    return Recipes_MatchShapeless(machine, inputs, inputCount);
}

const Recipe *Recipes_MatchSlots(const char *machine, const ItemStack *slots, int slotCount) {
    return Recipes_Match(machine, slots, slotCount);
}

static void ConsumeOne(ItemStack *s, int amount) {
    if (s->count <= (uint8_t)amount) { s->count = 0; s->id = 0; }
    else s->count = (uint8_t)(s->count - amount);
}

void Recipes_Consume(const Recipe *recipe, ItemStack *inputs, int inputCount) {
    if (recipe == NULL || inputs == NULL) return;

    if (recipe->shaped) {
        for (int c = 0; c < RECIPE_MAX_INPUTS && c < inputCount; c++) {
            if (recipe->inputs[c].count > 0 && inputs[c].count > 0)
                ConsumeOne(&inputs[c], recipe->inputs[c].count);
        }
        return;
    }

    bool drained[RECIPE_MAX_INPUTS] = { 0 };
    for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
        if (recipe->inputs[j].count == 0 || drained[j]) continue;
        ItemId id = recipe->inputs[j].id;
        int need = 0;
        for (int k = 0; k < RECIPE_MAX_INPUTS; k++) {
            if (recipe->inputs[k].id == id && recipe->inputs[k].count > 0) { need += recipe->inputs[k].count; drained[k] = true; }
        }
        for (int g = 0; g < inputCount && need > 0; g++) {
            if (inputs[g].id != id || inputs[g].count == 0) continue;
            int take = inputs[g].count < need ? inputs[g].count : need;
            ConsumeOne(&inputs[g], take);
            need -= take;
        }
    }
}

void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots, int slotCount) {
    Recipes_Consume(recipe, slots, slotCount);
}

const ItemStack *Recipe_Output(const Recipe *recipe) {
    static const ItemStack empty = {0};
    if (recipe == NULL) return &empty;
    for (int i = 0; i < RECIPE_MAX_OUTPUTS; i++)
        if (recipe->outputs[i].count > 0) return &recipe->outputs[i];
    return &empty;
}
