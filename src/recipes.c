#include "recipes.h"
#include "items.h"
#include "json.h"
#include "world.h"
#include "capability.h"
#include "deps/raylib.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include "energy_tier.h"

static Recipe recipes[MAX_RECIPES];
static int recipeCount;

static MachineDef machines[MAX_MACHINES];
static int machineCount;

typedef struct {
  int *items;
  int count;
  int cap;
} RecipeBucket;

static RecipeBucket machineBuckets[MAX_MACHINES];

static void RecipeBucket_Reset(RecipeBucket *b) {
  free(b->items);
  b->items = NULL;
  b->count = 0;
  b->cap = 0;
}

static void RecipeBucket_Push(RecipeBucket *b, int index) {
  if (b->count == b->cap) {
    int nc = b->cap == 0 ? 16 : b->cap * 2;
    int *ni = realloc(b->items, (size_t)nc * sizeof(int));
    if (ni == NULL)
      return;
    b->items = ni;
    b->cap = nc;
  }
  b->items[b->count++] = index;
}

static int Machine_FindIndex(const char *id) {
  if (id == NULL)
    return -1;
  for (int i = 0; i < machineCount; i++)
    if (strcasecmp(machines[i].id, id) == 0)
      return i;
  return -1;
}

void Recipes_Register(Recipe recipe) {
  if (recipeCount >= MAX_RECIPES)
    return;
  int index = recipeCount;
  recipes[recipeCount++] = recipe;
  int mi = Machine_FindIndex(recipe.machine);
  if (mi >= 0)
    RecipeBucket_Push(&machineBuckets[mi], index);
}

int Recipes_Count(void) { return recipeCount; }

const Recipe *Recipes_Get(int index) {
  if (index < 0 || index >= recipeCount)
    return NULL;
  return &recipes[index];
}

static void CopyMachineName(char *dst, size_t cap, const char *src) {
  if (src == NULL)
    src = RECIPE_MACHINE_CRAFTING_TABLE;
  strncpy(dst, src, cap - 1);
  dst[cap - 1] = 0;
}

static void CopyTag(char *dst, const char *src) {
  if (src == NULL)
    src = "";
  strncpy(dst, src, RECIPE_TAG_LEN - 1);
  dst[RECIPE_TAG_LEN - 1] = 0;
}

static bool IngredientFromJson(const Json *j, Ingredient *out, const char *path,
                               int recipeIndex, const char *field) {
  memset(out, 0, sizeof(*out));
  if (j == NULL || Json_IsNull(j))
    return true;
  if (Json_Type(j) != JSON_OBJECT) {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].%s must be object", path,
             recipeIndex, field);
    return false;
  }
  const char *item = Json_Str(Json_Get(j, "item"));
  const char *fluid = Json_Str(Json_Get(j, "fluid"));
  const Json *tag = Json_Get(j, "tag");
  if (tag == NULL)
    tag = Json_Get(j, "tags");
  double count = Json_Num(Json_Get(j, "count"), 1);

  if (item != NULL) {
    ItemId id = Item_FromName(item);
    if (id == ITEM_NONE) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s unknown item '%s'", path,
               recipeIndex, field, item);
      return false;
    }
    if (count < 1 || count > 9.0e15) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s invalid count %.0f for '%s'",
               path, recipeIndex, field, count, item);
      return false;
    }
    out->kind = INGREDIENT_ITEM;
    out->item = id;
    out->amount = (uint64_t)count;
    return true;
  }

  if (fluid != NULL) {
    FluidId id = Fluid_FromName(fluid);
    if (id == FLUID_NONE) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s unknown fluid '%s'", path,
               recipeIndex, field, fluid);
      return false;
    }
    double amount = Json_Num(Json_Get(j, "amount"), 0);
    if (amount < 1 || amount > 4294967295.0) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s invalid amount %.0f for '%s'",
               path, recipeIndex, field, amount, fluid);
      return false;
    }
    out->kind = INGREDIENT_FLUID;
    out->fluid = id;
    out->amount = (uint64_t)amount;
    return true;
  }

  if (tag != NULL) {
    if (count < 1 || count > 9.0e15) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s invalid count %.0f", path,
               recipeIndex, field, count);
      return false;
    }
    out->kind = INGREDIENT_TAG;
    out->amount = (uint64_t)count;
    if (Json_Type(tag) == JSON_STRING) {
      CopyTag(out->tags[0], Json_Str(tag));
      out->tagCount = 1;
    } else if (Json_Type(tag) == JSON_ARRAY) {
      int tn = Json_Len(tag);
      for (int t = 0; t < tn && out->tagCount < RECIPE_MAX_TAGS; t++) {
        const char *s = Json_Str(Json_At(tag, t));
        if (s != NULL && s[0] != 0)
          CopyTag(out->tags[out->tagCount++], s);
      }
    }
    if (out->tagCount == 0) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].%s has no valid tags", path,
               recipeIndex, field);
      return false;
    }
    return true;
  }

  TraceLog(LOG_WARNING, "[recipes] %s[%d].%s needs item, fluid or tag", path,
           recipeIndex, field);
  return false;
}

static bool RecipeEnergyFromJson(const Json *j, Recipe *r, const char *path,
                                 int recipeIndex) {
  r->energyType = RECIPE_ENERGY_NONE;
  r->euPerTick = 0;
  r->minTier = 0;
  const Json *e = Json_Get(j, "energy");
  if (e == NULL || Json_IsNull(e)) return true;
  if (Json_Type(e) != JSON_OBJECT) {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].energy must be object", path, recipeIndex);
    return false;
  }
  const char *type = Json_Str(Json_Get(e, "type"));
  if (type == NULL || strcasecmp(type, "eu") == 0) {
    r->energyType = RECIPE_ENERGY_EU;
  } else if (strcasecmp(type, "none") == 0) {
    r->energyType = RECIPE_ENERGY_NONE;
  } else {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.type unknown '%s'", path, recipeIndex, type);
    return false;
  }
  double eu = Json_Num(Json_Get(e, "euPerTick"), 0);
  if (r->energyType == RECIPE_ENERGY_EU) {
    if (eu <= 0 || eu > 4294967295.0) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.euPerTick invalid", path, recipeIndex);
      return false;
    }
    r->euPerTick = (uint32_t)eu;
  } else {
    r->euPerTick = (eu > 0 && eu <= 4294967295.0) ? (uint32_t)eu : 0;
  }
  const Json *mt = Json_Get(e, "minTier");
  if (mt && !Json_IsNull(mt)) {
    if (Json_Type(mt) == JSON_STRING) {
      const VoltageTierDef *def = VoltageTier_Find(Json_Str(mt));
      if (!def) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.minTier unknown '%s'", path, recipeIndex, Json_Str(mt));
        return false;
      }
      r->minTier = (uint8_t)def->tier;
    } else if (Json_Type(mt) == JSON_NUM) {
      int t = (int)Json_Num(mt, -1);
      if (t < 0 || t >= VOLT_COUNT) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.minTier invalid", path, recipeIndex);
        return false;
      }
      r->minTier = (uint8_t)t;
    } else {
      TraceLog(LOG_WARNING, "[recipes] %s[%d].energy.minTier invalid", path, recipeIndex);
      return false;
    }
  } else {
    r->minTier = 0;
  }
  if (r->energyType == RECIPE_ENERGY_NONE) {
    r->euPerTick = 0;
    r->minTier = 0;
  }
  return true;
}

static bool RecipeHasFluid(const Recipe *r) {
  for (int i = 0; i < RECIPE_MAX_INPUTS; i++)
    if (r->inputs[i].kind == INGREDIENT_FLUID && r->inputs[i].amount > 0)
      return true;
  for (int i = 0; i < RECIPE_MAX_OUTPUTS; i++)
    if (r->outputs[i].kind == INGREDIENT_FLUID && r->outputs[i].amount > 0)
      return true;
  return false;
}

void Recipes_LoadFile(const char *path) {
  recipeCount = 0;
  memset(recipes, 0, sizeof(recipes));
  for (int i = 0; i < MAX_MACHINES; i++)
    RecipeBucket_Reset(&machineBuckets[i]);

  Json *root = Json_ParseFile(path);
  if (root == NULL) {
    TraceLog(LOG_WARNING, "[recipes] failed to parse %s", path);
    return;
  }

  const Json *arr =
      Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "recipes");
  int n = Json_Len(arr);
  for (int i = 0; i < n; i++) {
    const Json *j = Json_At(arr, i);
    if (j == NULL)
      continue;

    Recipe r;
    memset(&r, 0, sizeof(r));
    const char *machine = Json_Str(Json_Get(j, "machine"));
    CopyMachineName(r.machine, sizeof(r.machine), machine);
    bool ok = true;
    if (Machine_Find(r.machine) == NULL) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d] unknown machine '%s'", path, i,
               r.machine);
      ok = false;
    }
    r.shaped = Json_Bool(Json_Get(j, "shaped"), false);
    r.time = (unsigned int)Json_Num(Json_Get(j, "time"), 0);
    if (!RecipeEnergyFromJson(j, &r, path, i)) {
      ok = false;
    }
    const Json *inputs = Json_Get(j, "inputs");
    if (inputs == NULL)
      inputs = Json_Get(j, "reqs");
    int inN = Json_Len(inputs);
    if (inN > RECIPE_MAX_INPUTS) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d] too many inputs (%d>%d)", path, i,
               inN, RECIPE_MAX_INPUTS);
      ok = false;
    }
    for (int c = 0; c < RECIPE_MAX_INPUTS && c < inN && ok; c++)
      ok = IngredientFromJson(Json_At(inputs, c), &r.inputs[c], path, i,
                              "inputs");

    const Json *outputs = Json_Get(j, "outputs");
    int outN = 0;
    if (outputs != NULL && Json_Len(outputs) > 0) {
      outN = Json_Len(outputs);
      if (outN > RECIPE_MAX_OUTPUTS) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d] too many outputs (%d>%d)", path,
                 i, outN, RECIPE_MAX_OUTPUTS);
        ok = false;
      }
      for (int c = 0; c < RECIPE_MAX_OUTPUTS && c < outN && ok; c++) {
        const Json *oj = Json_At(outputs, c);
        ok = IngredientFromJson(oj, &r.outputs[c], path, i, "outputs");
        if (!ok)
          break;
        double chance = Json_Num(Json_Get(oj, "chance"), 100);
        if (chance < 0) chance = 0;
        if (chance > 100) chance = 100;
        r.outputChance[c] = (uint8_t)chance;
      }
    } else {
      ok = IngredientFromJson(Json_Get(j, "result"), &r.outputs[0], path, i,
                              "result") &&
           r.outputs[0].amount > 0;
      r.outputChance[0] = 100;
      if (!ok)
        TraceLog(LOG_WARNING, "[recipes] %s[%d] missing valid output", path, i);
    }

    for (int c = 0; ok && c < RECIPE_MAX_OUTPUTS; c++) {
      if (r.outputs[c].amount == 0)
        continue;
      if (r.outputs[c].kind == INGREDIENT_TAG) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d] output %d cannot be a tag",
                 path, i, c);
        ok = false;
      }
    }
    if (ok && r.shaped && RecipeHasFluid(&r)) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d] shaped recipe cannot use fluids",
               path, i);
      ok = false;
    }

    bool hasIn = false, hasOut = false;
    for (int c = 0; c < RECIPE_MAX_INPUTS; c++)
      if (r.inputs[c].amount > 0)
        hasIn = true;
    for (int c = 0; c < RECIPE_MAX_OUTPUTS; c++)
      if (r.outputs[c].amount > 0)
        hasOut = true;
    if (!hasIn || !hasOut) {
      TraceLog(LOG_WARNING, "[recipes] %s[%d] skipped: empty inputs/outputs",
               path, i);
      ok = false;
    }
    if (ok)
      Recipes_Register(r);
  }

  Json_Free(root);
}

void Machines_Init(void) {
  MachineDef crafting = {0};
  CopyMachineName(crafting.id, sizeof(crafting.id),
                  RECIPE_MACHINE_CRAFTING_TABLE);
  CopyMachineName(crafting.name, sizeof(crafting.name), "Crafting Table");
  crafting.inputSlots = 9;
  crafting.outputSlots = 1;
  crafting.slotCount = 10;
  for(int i=0;i<9;i++) crafting.slots[i].role=MACHINE_SLOT_INPUT;
  crafting.slots[9].role=MACHINE_SLOT_OUTPUT; crafting.slots[9].takeOnly=true;
  Machine_Register(crafting);
}

void Recipes_Init(void) {
  Machines_Init();
  Recipes_LoadFile("assets/recipes.json");
}

void Recipes_Shutdown(void) {
  recipeCount = 0;
  memset(recipes, 0, sizeof(recipes));
  for (int i = 0; i < MAX_MACHINES; i++)
    RecipeBucket_Reset(&machineBuckets[i]);
}

void Machines_Shutdown(void) {
  machineCount = 0;
  memset(machines, 0, sizeof(machines));
}

bool Machine_Register(MachineDef def) {
  if (machineCount >= MAX_MACHINES) {
    TraceLog(LOG_WARNING, "[machines] registry full, cannot register '%s'",
             def.id);
    return false;
  }
  if (def.id[0] == 0) {
    TraceLog(LOG_WARNING, "[machines] missing id");
    return false;
  }
  for (int i = 0; i < machineCount; i++) {
    if (strcasecmp(machines[i].id, def.id) == 0) {
      TraceLog(LOG_WARNING, "[machines] duplicate id '%s'", def.id);
      return false;
    }
  }
  if (def.slotCount < 0 || def.slotCount > MAX_MACHINE_SLOTS) {
    TraceLog(LOG_WARNING, "[machines] invalid slotCount %d for '%s'",
             def.slotCount, def.id);
    return false;
  }
  machines[machineCount++] = def;
  return true;
}

const MachineSlot *Machine_Slot(const MachineDef *m, int slot) {
  if (m == NULL || slot < 0 || slot >= m->slotCount)
    return NULL;
  return &m->slots[slot];
}

int MachineCtx_GetProgress(MachineContext *ctx) {
  return (ctx && ctx->state) ? ctx->state->progress : 0;
}

void MachineCtx_SetProgress(MachineContext *ctx, int progress) {
  if (ctx && ctx->state) ctx->state->progress = progress;
}

ItemStack *MachineCtx_Slot(MachineContext *ctx, int slot) {
  if (!ctx || !ctx->state || !ctx->def || slot < 0 || slot >= ctx->def->slotCount)
    return NULL;
  return BlockState_Slot(ctx->state, slot);
}

typedef struct {
  struct World *world;
  int x, y, z;
  const MachineDef *m;
  void (*fn)(MachineContext *ctx, void *ud);
  void *ud;
} MachineEditWrap;

static void MachineEditThunk(BlockState *st, void *ud) {
  MachineEditWrap *w = (MachineEditWrap*)ud;
  if (!st || !w || !w->m) return;
  BlockState_EnsureSlots(st, w->m->slotCount);
  MachineContext ctx = {w->world, w->x, w->y, w->z, st, w->m};
  w->fn(&ctx, w->ud);
}

bool Machine_Edit(struct World *w, int x, int y, int z, const MachineDef *m,
                  void (*fn)(MachineContext *ctx, void *ud), void *ud) {
  if (!w || !m || !fn) return false;
  MachineEditWrap wrap = {w, x, y, z, m, fn, ud};
  World_BlockStateEdit(w, x, y, z, MachineEditThunk, &wrap);
  return true;
}

bool Machine_SlotAccept(const MachineDef *m, int slot, ItemId id,
                        uint64_t count) {
  if (id == ITEM_NONE || count == 0)
    return true;
  const MachineSlot *s = Machine_Slot(m, slot);
  if (s == NULL)
    return true;
  if (s->takeOnly)
    return false;
  if (s->role == MACHINE_SLOT_OUTPUT)
    return false;
  if (s->acceptTag != NULL && !Item_HasTag(id, s->acceptTag))
    return false;
  if (s->accept != NULL && !s->accept(m, slot, id, count))
    return false;
  return true;
}

const MachineDef *Machine_Find(const char *id) {
  if (id == NULL)
    return NULL;
  for (int i = 0; i < machineCount; i++)
    if (strcasecmp(machines[i].id, id) == 0)
      return &machines[i];
  return NULL;
}

int Machine_Count(void) { return machineCount; }

const MachineDef *Machine_Get(int index) {
  if (index < 0 || index >= machineCount)
    return NULL;
  return &machines[index];
}

static ItemStack InputAt(const ItemStack *inputs, int inputCount, int i) {
  if (inputs == NULL || i < 0 || i >= inputCount)
    return (ItemStack){0};
  return inputs[i];
}

static bool ShapedGridMatches(const Recipe *r, const ItemStack *inputs,
                              int inputCount) {
  int gridW = (inputCount == 9) ? 3 : inputCount;
  int gridH = (inputCount == 9) ? 3 : 1;
  if (gridW <= 0)
    return false;

  int rminx = gridW, rminy = gridH, rmaxx = -1, rmaxy = -1;
  for (int y = 0; y < gridH; y++)
    for (int x = 0; x < gridW; x++) {
      int c = y * gridW + x;
      if (c < RECIPE_MAX_INPUTS && r->inputs[c].amount > 0 &&
          r->inputs[c].kind != INGREDIENT_FLUID) {
        if (x < rminx) rminx = x;
        if (x > rmaxx) rmaxx = x;
        if (y < rminy) rminy = y;
        if (y > rmaxy) rmaxy = y;
      }
    }
  if (rmaxx < 0)
    return false;

  int imin = gridW, jmin = gridH, imax = -1, jmax = -1;
  for (int y = 0; y < gridH; y++)
    for (int x = 0; x < gridW; x++) {
      ItemStack in = InputAt(inputs, inputCount, y * gridW + x);
      if (in.count > 0) {
        if (x < imin) imin = x;
        if (x > imax) imax = x;
        if (y < jmin) jmin = y;
        if (y > jmax) jmax = y;
      }
    }
  if (imax < 0)
    return false;

  int rw = rmaxx - rminx + 1, rh = rmaxy - rminy + 1;
  if (rw != imax - imin + 1 || rh != jmax - jmin + 1)
    return false;

  for (int dy = 0; dy < rh; dy++)
    for (int dx = 0; dx < rw; dx++) {
      ItemStack in =
          InputAt(inputs, inputCount, (jmin + dy) * gridW + (imin + dx));
      const Ingredient *req = &r->inputs[(rminy + dy) * gridW + (rminx + dx)];
      bool reqE = req->amount == 0 || req->kind == INGREDIENT_FLUID;
      bool inE = in.count == 0;
      if (reqE != inE)
        return false;
      if (!reqE && (!Ingredient_MatchesItem(req, in.id) || in.count < req->amount))
        return false;
    }
  return true;
}

static bool ShapelessItemsMatch(const Recipe *r, const ItemStack *inputs,
                                int inputCount) {
  for (int g = 0; g < inputCount; g++) {
    ItemStack in = InputAt(inputs, inputCount, g);
    if (in.count == 0)
      continue;
    bool found = false;
    for (int j = 0; j < RECIPE_MAX_INPUTS && !found; j++) {
      const Ingredient *ing = &r->inputs[j];
      if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
        continue;
      if (Ingredient_MatchesItem(ing, in.id))
        found = true;
    }
    if (!found)
      return false;
  }

  uint64_t remaining[MAX_MACHINE_SLOTS];
  int n = inputCount < MAX_MACHINE_SLOTS ? inputCount : MAX_MACHINE_SLOTS;
  for (int g = 0; g < n; g++)
    remaining[g] = inputs[g].count;

  for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
    const Ingredient *ing = &r->inputs[j];
    if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
      continue;
    uint64_t need = ing->amount;
    for (int g = 0; g < n && need > 0; g++) {
      if (remaining[g] == 0)
        continue;
      if (!Ingredient_MatchesItem(ing, inputs[g].id))
        continue;
      uint64_t take = remaining[g] < need ? remaining[g] : need;
      remaining[g] -= take;
      need -= take;
    }
    if (need > 0)
      return false;
  }
  return true;
}

static bool FluidIngredientsMatch(const Recipe *r, const FluidStack *fluids,
                                  int fluidCount) {
  uint64_t remaining[BLOCK_FLUID_TANKS_MAX];
  int n = fluidCount < BLOCK_FLUID_TANKS_MAX ? fluidCount : BLOCK_FLUID_TANKS_MAX;
  for (int g = 0; g < n; g++)
    remaining[g] = fluids ? fluids[g].amount : 0;
  for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
    const Ingredient *ing = &r->inputs[j];
    if (ing->kind != INGREDIENT_FLUID || ing->amount == 0)
      continue;
    uint64_t need = ing->amount;
    for (int g = 0; g < n && need > 0; g++) {
      if (remaining[g] == 0 || fluids[g].id != ing->fluid)
        continue;
      uint64_t take = remaining[g] < need ? remaining[g] : need;
      remaining[g] -= take;
      need -= take;
    }
    if (need > 0)
      return false;
  }
  return true;
}

const Recipe *Recipes_MatchShaped(const char *machine, const ItemStack *inputs,
                                  int inputCount) {
  int mi = Machine_FindIndex(machine);
  if (mi < 0)
    return NULL;
  RecipeBucket *bucket = &machineBuckets[mi];
  for (int b = 0; b < bucket->count; b++) {
    const Recipe *r = &recipes[bucket->items[b]];
    if (!r->shaped)
      continue;
    if (ShapedGridMatches(r, inputs, inputCount) &&
        FluidIngredientsMatch(r, NULL, 0))
      return r;
  }
  return NULL;
}

const Recipe *Recipes_MatchShapeless(const char *machine,
                                     const ItemStack *inputs, int inputCount) {
  int mi = Machine_FindIndex(machine);
  if (mi < 0)
    return NULL;
  RecipeBucket *bucket = &machineBuckets[mi];
  for (int b = 0; b < bucket->count; b++) {
    const Recipe *r = &recipes[bucket->items[b]];
    if (r->shaped)
      continue;
    if (ShapelessItemsMatch(r, inputs, inputCount) &&
        FluidIngredientsMatch(r, NULL, 0))
      return r;
  }
  return NULL;
}

const Recipe *Recipes_Match(const char *machine, const ItemStack *inputs,
                            int inputCount) {
  const Recipe *r = Recipes_MatchShaped(machine, inputs, inputCount);
  if (r != NULL)
    return r;
  return Recipes_MatchShapeless(machine, inputs, inputCount);
}

const Recipe *Recipes_MatchExtended(const char *machine, const ItemStack *items,
                                    int itemCount, const FluidStack *fluids,
                                    int fluidCount) {
  int mi = Machine_FindIndex(machine);
  if (mi < 0)
    return NULL;
  RecipeBucket *bucket = &machineBuckets[mi];
  for (int b = 0; b < bucket->count; b++) {
    const Recipe *r = &recipes[bucket->items[b]];
    bool itemOk = r->shaped ? ShapedGridMatches(r, items, itemCount)
                            : ShapelessItemsMatch(r, items, itemCount);
    if (!itemOk)
      continue;
    if (!FluidIngredientsMatch(r, fluids, fluidCount))
      continue;
    return r;
  }
  return NULL;
}

const Recipe *Recipes_MatchSlots(const char *machine, const ItemStack *slots,
                                 int slotCount) {
  return Recipes_Match(machine, slots, slotCount);
}

static void ConsumeOne(ItemStack *s, uint64_t amount) {
  if (s->count <= amount) {
    s->count = 0;
    s->id = 0;
  } else
    s->count -= amount;
}

void Recipes_Consume(const Recipe *recipe, ItemStack *inputs, int inputCount) {
  if (recipe == NULL || inputs == NULL)
    return;

  if (recipe->shaped) {
    int gridW = (inputCount == 9) ? 3 : inputCount;
    int gridH = (inputCount == 9) ? 3 : 1;
    int rminx = gridW, rminy = gridH, rmaxx = -1, rmaxy = -1;
    for (int y = 0; y < gridH; y++)
      for (int x = 0; x < gridW; x++) {
        int c = y * gridW + x;
        if (c < RECIPE_MAX_INPUTS && recipe->inputs[c].amount > 0 &&
            recipe->inputs[c].kind != INGREDIENT_FLUID) {
          if (x < rminx) rminx = x;
          if (x > rmaxx) rmaxx = x;
          if (y < rminy) rminy = y;
          if (y > rmaxy) rmaxy = y;
        }
      }
    int imin = gridW, jmin = gridH, imax = -1, jmax = -1;
    for (int y = 0; y < gridH; y++)
      for (int x = 0; x < gridW; x++) {
        ItemStack in = InputAt(inputs, inputCount, y * gridW + x);
        if (in.count > 0) {
          if (x < imin) imin = x;
          if (x > imax) imax = x;
          if (y < jmin) jmin = y;
          if (y > jmax) jmax = y;
        }
      }
    int rw = (rmaxx >= 0 && imax >= 0) ? rmaxx - rminx + 1 : 0;
    int rh = (rmaxx >= 0 && imax >= 0) ? rmaxy - rminy + 1 : 0;
    for (int dy = 0; dy < rh; dy++)
      for (int dx = 0; dx < rw; dx++) {
        const Ingredient *req =
            &recipe->inputs[(rminy + dy) * gridW + (rminx + dx)];
        int gi = (jmin + dy) * gridW + (imin + dx);
        if (req->amount > 0 && req->kind != INGREDIENT_FLUID &&
            gi < inputCount && inputs[gi].count > 0 &&
            Ingredient_MatchesItem(req, inputs[gi].id))
          ConsumeOne(&inputs[gi], req->amount);
      }
    return;
  }

  for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
    const Ingredient *ing = &recipe->inputs[j];
    if (ing->amount == 0 || ing->kind == INGREDIENT_FLUID)
      continue;
    uint64_t need = ing->amount;
    for (int g = 0; g < inputCount && need > 0; g++) {
      if (inputs[g].count == 0 || !Ingredient_MatchesItem(ing, inputs[g].id))
        continue;
      uint64_t take = inputs[g].count < need ? inputs[g].count : need;
      ConsumeOne(&inputs[g], take);
      need -= take;
    }
  }
}

void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots,
                          int slotCount) {
  Recipes_Consume(recipe, slots, slotCount);
}

const Ingredient *Recipe_Output(const Recipe *recipe) {
  static const Ingredient empty = {0};
  if (recipe == NULL)
    return &empty;
  for (int i = 0; i < RECIPE_MAX_OUTPUTS; i++)
    if (recipe->outputs[i].amount > 0)
      return &recipe->outputs[i];
  return &empty;
}

ItemId Recipe_FindItemForTag(const char *tag) {
  if (tag == NULL || tag[0] == 0)
    return ITEM_NONE;
  for (ItemId i = 1; i < Item_Count(); i++)
    if (Item_HasTag(i, tag))
      return i;
  return ITEM_NONE;
}

int Recipes_FindByOutput(ItemId id, int *outIndices, int max) {
  int n = 0;
  for (int i = 0; i < recipeCount && n < max; i++) {
    for (int o = 0; o < RECIPE_MAX_OUTPUTS; o++) {
      if (recipes[i].outputs[o].amount > 0 &&
          Ingredient_MatchesItem(&recipes[i].outputs[o], id)) {
        outIndices[n++] = i;
        break;
      }
    }
  }
  return n;
}

int Recipes_FindByInput(ItemId id, int *outIndices, int max) {
  int n = 0;
  for (int i = 0; i < recipeCount && n < max; i++) {
    for (int o = 0; o < RECIPE_MAX_INPUTS; o++) {
      if (recipes[i].inputs[o].amount > 0 &&
          Ingredient_MatchesItem(&recipes[i].inputs[o], id)) {
        outIndices[n++] = i;
        break;
      }
    }
  }
  return n;
}
