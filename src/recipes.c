#include "recipes.h"
#include "items.h"
#include "json.h"
#include "world.h"
#include "capability.h"
#include "deps/raylib.h"
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include "energy_tier.h"

static Recipe recipes[MAX_RECIPES];
static int recipeCount;

static MachineDef machines[MAX_MACHINES];
static int machineCount;

void Recipes_Register(Recipe recipe) {
  if (recipeCount < MAX_RECIPES)
    recipes[recipeCount++] = recipe;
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

static bool SlotFromJson(const Json *j, ItemStack *out, const char *path,
                         int recipeIndex, const char *field) {
  *out = (ItemStack){0, 0};
  if (j == NULL || Json_IsNull(j))
    return true;
  const char *item = Json_Str(Json_Get(j, "item"));
  if (item == NULL) {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].%s missing item name", path,
             recipeIndex, field);
    return false;
  }
  ItemId id = Item_FromName(item);
  if (id == ITEM_NONE) {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].%s unknown item '%s'", path,
             recipeIndex, field, item);
    return false;
  }
  int count = (int)Json_Num(Json_Get(j, "count"), 1);
  if (count <= 0 || count > 255) {
    TraceLog(LOG_WARNING, "[recipes] %s[%d].%s invalid count %d for '%s'", path,
             recipeIndex, field, count, item);
    return false;
  }
  out->id = id;
  out->count = (uint8_t)count;
  return true;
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

void Recipes_LoadFile(const char *path) {
  recipeCount = 0;
  memset(recipes, 0, sizeof(recipes));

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
      ok = SlotFromJson(Json_At(inputs, c), &r.inputs[c], path, i, "inputs");

    const Json *outputs = Json_Get(j, "outputs");
    int outN = 0;
    if (outputs != NULL && Json_Len(outputs) > 0) {
      outN = Json_Len(outputs);
      if (outN > RECIPE_MAX_OUTPUTS) {
        TraceLog(LOG_WARNING, "[recipes] %s[%d] too many outputs (%d>%d)", path,
                 i, outN, RECIPE_MAX_OUTPUTS);
        ok = false;
      }
      for (int c = 0; c < RECIPE_MAX_OUTPUTS && c < outN && ok; c++)
        ok = SlotFromJson(Json_At(outputs, c), &r.outputs[c], path, i,
                          "outputs");
    } else {
      ok = SlotFromJson(Json_Get(j, "result"), &r.outputs[0], path, i,
                        "result") &&
           r.outputs[0].id != ITEM_NONE;
      if (!ok)
        TraceLog(LOG_WARNING, "[recipes] %s[%d] missing valid output", path, i);
    }
    bool hasIn = false, hasOut = false;
    for (int c = 0; c < RECIPE_MAX_INPUTS; c++)
      if (r.inputs[c].id != ITEM_NONE)
        hasIn = true;
    for (int c = 0; c < RECIPE_MAX_OUTPUTS; c++)
      if (r.outputs[c].id != ITEM_NONE)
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
  recipeCount = 0;
  memset(recipes, 0, sizeof(recipes));
  Machines_Init();
  Recipes_LoadFile("assets/recipes.json");
}

void Recipes_Shutdown(void) {
  recipeCount = 0;
  memset(recipes, 0, sizeof(recipes));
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
                        uint8_t count) {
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

const Recipe *Recipes_MatchShaped(const char *machine, const ItemStack *inputs,
                                  int inputCount) {
  int gridW = (inputCount == 9) ? 3 : inputCount;
  int gridH = (inputCount == 9) ? 3 : 1;
  for (int i = 0; i < recipeCount; i++) {
    const Recipe *r = &recipes[i];
    if (!r->shaped || strcasecmp(r->machine, machine) != 0)
      continue;

    int rminx = gridW, rminy = gridH, rmaxx = -1, rmaxy = -1;
    for (int y = 0; y < gridH; y++)
      for (int x = 0; x < gridW; x++) {
        int c = y * gridW + x;
        if (c < RECIPE_MAX_INPUTS && r->inputs[c].count > 0) {
          if (x < rminx)
            rminx = x;
          if (x > rmaxx)
            rmaxx = x;
          if (y < rminy)
            rminy = y;
          if (y > rmaxy)
            rmaxy = y;
        }
      }
    if (rmaxx < 0)
      continue;

    int imin = gridW, jmin = gridH, imax = -1, jmax = -1;
    for (int y = 0; y < gridH; y++)
      for (int x = 0; x < gridW; x++) {
        ItemStack in = InputAt(inputs, inputCount, y * gridW + x);
        if (in.count > 0) {
          if (x < imin)
            imin = x;
          if (x > imax)
            imax = x;
          if (y < jmin)
            jmin = y;
          if (y > jmax)
            jmax = y;
        }
      }
    if (imax < 0)
      continue;

    int rw = rmaxx - rminx + 1, rh = rmaxy - rminy + 1;
    if (rw != imax - imin + 1 || rh != jmax - jmin + 1)
      continue;

    bool ok = true;
    for (int dy = 0; dy < rh && ok; dy++)
      for (int dx = 0; dx < rw; dx++) {
        ItemStack in =
            InputAt(inputs, inputCount, (jmin + dy) * gridW + (imin + dx));
        ItemStack req = r->inputs[(rminy + dy) * gridW + (rminx + dx)];
        bool reqE = req.count == 0, inE = in.count == 0;
        if (reqE != inE) {
          ok = false;
          break;
        }
        if (!reqE && (in.id != req.id || in.count < req.count)) {
          ok = false;
          break;
        }
      }
    if (ok)
      return r;
  }
  return NULL;
}

const Recipe *Recipes_MatchShapeless(const char *machine,
                                     const ItemStack *inputs, int inputCount) {
  for (int i = 0; i < recipeCount; i++) {
    const Recipe *r = &recipes[i];
    if (r->shaped || strcasecmp(r->machine, machine) != 0)
      continue;

    bool foreign = false;
    for (int g = 0; g < inputCount && !foreign; g++) {
      ItemStack in = InputAt(inputs, inputCount, g);
      if (in.count == 0)
        continue;
      bool found = false;
      for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
        if (r->inputs[j].count > 0 && in.id == r->inputs[j].id) {
          found = true;
          break;
        }
      }
      if (!found)
        foreign = true;
    }
    if (foreign)
      continue;

    bool ok = true;
    bool checked[RECIPE_MAX_INPUTS] = {0};
    for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
      if (r->inputs[j].count == 0 || checked[j])
        continue;
      int need = 0, have = 0;
      for (int k = 0; k < RECIPE_MAX_INPUTS; k++) {
        if (r->inputs[k].id == r->inputs[j].id) {
          need += r->inputs[k].count;
          checked[k] = true;
        }
      }
      for (int g = 0; g < inputCount; g++) {
        ItemStack in = InputAt(inputs, inputCount, g);
        if (in.id == r->inputs[j].id)
          have += in.count;
      }
      if (have < need) {
        ok = false;
        break;
      }
    }
    if (ok)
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

const Recipe *Recipes_MatchSlots(const char *machine, const ItemStack *slots,
                                 int slotCount) {
  return Recipes_Match(machine, slots, slotCount);
}

static void ConsumeOne(ItemStack *s, int amount) {
  if (s->count <= (uint8_t)amount) {
    s->count = 0;
    s->id = 0;
  } else
    s->count = (uint8_t)(s->count - amount);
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
        if (c < RECIPE_MAX_INPUTS && recipe->inputs[c].count > 0) {
          if (x < rminx)
            rminx = x;
          if (x > rmaxx)
            rmaxx = x;
          if (y < rminy)
            rminy = y;
          if (y > rmaxy)
            rmaxy = y;
        }
      }
    int imin = gridW, jmin = gridH, imax = -1, jmax = -1;
    for (int y = 0; y < gridH; y++)
      for (int x = 0; x < gridW; x++) {
        ItemStack in = InputAt(inputs, inputCount, y * gridW + x);
        if (in.count > 0) {
          if (x < imin)
            imin = x;
          if (x > imax)
            imax = x;
          if (y < jmin)
            jmin = y;
          if (y > jmax)
            jmax = y;
        }
      }
    int rw = (rmaxx >= 0 && imax >= 0) ? rmaxx - rminx + 1 : 0;
    int rh = (rmaxx >= 0 && imax >= 0) ? rmaxy - rminy + 1 : 0;
    for (int dy = 0; dy < rh; dy++)
      for (int dx = 0; dx < rw; dx++) {
        ItemStack req = recipe->inputs[(rminy + dy) * gridW + (rminx + dx)];
        int gi = (jmin + dy) * gridW + (imin + dx);
        if (req.count > 0 && gi < inputCount && inputs[gi].count > 0)
          ConsumeOne(&inputs[gi], req.count);
      }
    return;
  }

  bool drained[RECIPE_MAX_INPUTS] = {0};
  for (int j = 0; j < RECIPE_MAX_INPUTS; j++) {
    if (recipe->inputs[j].count == 0 || drained[j])
      continue;
    ItemId id = recipe->inputs[j].id;
    int need = 0;
    for (int k = 0; k < RECIPE_MAX_INPUTS; k++) {
      if (recipe->inputs[k].id == id && recipe->inputs[k].count > 0) {
        need += recipe->inputs[k].count;
        drained[k] = true;
      }
    }
    for (int g = 0; g < inputCount && need > 0; g++) {
      if (inputs[g].id != id || inputs[g].count == 0)
        continue;
      int take = inputs[g].count < need ? inputs[g].count : need;
      ConsumeOne(&inputs[g], take);
      need -= take;
    }
  }
}

void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots,
                          int slotCount) {
  Recipes_Consume(recipe, slots, slotCount);
}

const ItemStack *Recipe_Output(const Recipe *recipe) {
  static const ItemStack empty = {0};
  if (recipe == NULL)
    return &empty;
  for (int i = 0; i < RECIPE_MAX_OUTPUTS; i++)
    if (recipe->outputs[i].count > 0)
      return &recipe->outputs[i];
  return &empty;
}

int Recipes_FindByOutput(ItemId id, int *outIndices, int max) {
  int n=0;
  for (int i=0;i<recipeCount && n<max;i++) {
    for (int o=0;o<RECIPE_MAX_OUTPUTS;o++) {
      if (recipes[i].outputs[o].id==id && recipes[i].outputs[o].count>0) { outIndices[n++]=i; break; }
    }
  }
  return n;
}

int Recipes_FindByInput(ItemId id, int *outIndices, int max) {
  int n=0;
  for (int i=0;i<recipeCount && n<max;i++) {
    for (int o=0;o<RECIPE_MAX_INPUTS;o++) {
      if (recipes[i].inputs[o].id==id && recipes[i].inputs[o].count>0) { outIndices[n++]=i; break; }
    }
  }
  return n;
}
