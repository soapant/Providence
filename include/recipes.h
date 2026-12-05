#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "items.h"
#include "block.h"
#include "world.h"
#include "energy_tier.h"

struct World;
struct BlockState;
struct GameState;
struct GuiScreen;
struct GuiLayout;

#define MAX_RECIPES 256
#define RECIPE_MACHINE_NAME_MAX 32
#define RECIPE_MAX_INPUTS 16
#define RECIPE_MAX_OUTPUTS 16

#define RECIPE_MACHINE_CRAFTING_TABLE "crafting_table"

typedef enum RecipeEnergyType {
  RECIPE_ENERGY_NONE = 0,
  RECIPE_ENERGY_EU = 1,
} RecipeEnergyType;

typedef struct {
  char machine[RECIPE_MACHINE_NAME_MAX];
  bool shaped;
  ItemStack inputs[RECIPE_MAX_INPUTS];
  ItemStack outputs[RECIPE_MAX_OUTPUTS];
  unsigned int time;
  RecipeEnergyType energyType;
  uint32_t euPerTick;
  uint8_t minTier;
} Recipe;

#define MAX_MACHINES 128
#define MAX_MACHINE_SLOTS 32

typedef enum MachineSlotRole {
  MACHINE_SLOT_INPUT = 0,
  MACHINE_SLOT_OUTPUT = 1,
  MACHINE_SLOT_AUX = 2,
} MachineSlotRole;

struct MachineDef;
typedef bool (*MachineSlotAcceptFn)(const struct MachineDef *m, int slot,
                                    ItemId id, uint64_t count);

typedef struct MachineSlot {
  MachineSlotRole role;
  const char *acceptTag;
  MachineSlotAcceptFn accept;
  int max;
  bool takeOnly;
} MachineSlot;

typedef struct MachineFluidTankDef {
  uint32_t capacity;
  bool input;
  bool output;
  const char *fluidTag;
  uint8_t sides;
} MachineFluidTankDef;

typedef struct MachineEnergyStorageDef {
  uint64_t capacity;
  uint64_t maxReceive;
  uint64_t maxExtract;
  bool input;
  bool output;
  uint8_t sides;
} MachineEnergyStorageDef;

typedef struct MachineDef MachineDef;
typedef struct MachineContext MachineContext;
typedef void (*MachineBuildGuiSlotsFn)(struct GuiScreen *scr, struct GuiLayout *l,
                                       struct GameState *game, const MachineDef *m,
                                       ItemStack *previewSlots, bool bound);

typedef void (*MachineTickFn)(MachineContext *ctx);

typedef enum MachineKind {
  MACHINE_KIND_PRIMITIVE = 0,
  MACHINE_KIND_EU_CONSUMER = 1,
  MACHINE_KIND_EU_PRODUCER = 2,
} MachineKind;

typedef struct MachineDef {
  char id[RECIPE_MACHINE_NAME_MAX];
  char name[RECIPE_MACHINE_NAME_MAX];
  int inputSlots;
  int outputSlots;
  int slotCount;
  MachineSlot slots[MAX_MACHINE_SLOTS];
  int fluidTankCount;
  MachineFluidTankDef fluidTanks[BLOCK_FLUID_TANKS_MAX];
  int energyStorageCount;
  MachineEnergyStorageDef energyStorages[4];
  MachineKind kind;
  uint8_t voltageTier;
  MachineBuildGuiSlotsFn buildGuiSlots;
  MachineTickFn tickFn;
} MachineDef;

typedef struct MachineContext {
  struct World *world;
  int x, y, z;
  struct BlockState *state;
  const MachineDef *def;
} MachineContext;

bool Machine_Edit(struct World *w, int x, int y, int z, const MachineDef *m,
                  void (*fn)(MachineContext *ctx, void *ud), void *ud);

void Recipes_Init(void);
void Recipes_Shutdown(void);
void Machines_Shutdown(void);
void Recipes_Register(Recipe recipe);
void Recipes_LoadFile(const char *path);
int Recipes_Count(void);
const Recipe *Recipes_Get(int index);
const Recipe *Recipes_MatchShaped(const char *machine, const ItemStack *inputs,
                                  int inputCount);
const Recipe *Recipes_MatchShapeless(const char *machine,
                                     const ItemStack *inputs, int inputCount);
const Recipe *Recipes_Match(const char *machine, const ItemStack *inputs,
                            int inputCount);
void Recipes_Consume(const Recipe *recipe, ItemStack *inputs, int inputCount);
const Recipe *Recipes_MatchSlots(const char *machine, const ItemStack *slots,
                                 int slotCount);
void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots,
                          int slotCount);
const ItemStack *Recipe_Output(const Recipe *recipe);
int Recipes_FindByOutput(ItemId id, int *outIndices, int max);
int Recipes_FindByInput(ItemId id, int *outIndices, int max);

void Machines_Init(void);
bool Machine_Register(MachineDef def);
bool Machine_SlotAccept(const MachineDef *m, int slot, ItemId id,
                        uint64_t count);
const MachineSlot *Machine_Slot(const MachineDef *m, int slot);
int MachineCtx_GetProgress(MachineContext *ctx);
void MachineCtx_SetProgress(MachineContext *ctx, int progress);
ItemStack *MachineCtx_Slot(MachineContext *ctx, int slot);

static inline const Recipe *Machine_FindRecipe(const MachineContext *ctx, const ItemStack *inputs, int inputCount,
                                               RecipeEnergyType energyType) {
  if (!ctx || !ctx->def) return NULL;
  const Recipe *r = Recipes_MatchSlots(ctx->def->id, inputs, inputCount);
  if (!r) return NULL;
  if (r->energyType != energyType) return NULL;
  if (energyType == RECIPE_ENERGY_EU) {
    if (r->minTier > ctx->def->voltageTier) return NULL;
  }
  return r;
}

static inline bool Machine_CanOutputRecipe(const Recipe *r, const ItemStack *output) {
  const ItemStack *res = Recipe_Output(r);
  return res && res->count > 0 && ItemStack_CanMerge(output, res->id, res->count);
}

static inline BlockEnergyStorage *MachineCtx_Energy(MachineContext *ctx, int storage) {
  if (!ctx || !ctx->state || !ctx->def) return NULL;
  if (storage < 0 || storage >= ctx->def->energyStorageCount) return NULL;
  if (storage >= ctx->state->energyCount) return NULL;
  return &ctx->state->energy[storage];
}

static inline bool Machine_OutputsFit(MachineContext *ctx, const Recipe *r,
                                      const int *outputSlots, int outN,
                                      bool commit) {
  ItemStack tmp[MAX_MACHINE_SLOTS];
  if (outN > MAX_MACHINE_SLOTS) return false;
  for (int i = 0; i < outN; i++) {
    ItemStack *s = MachineCtx_Slot(ctx, outputSlots[i]);
    if (!s) return false;
    tmp[i] = *s;
  }
  for (int o = 0; o < RECIPE_MAX_OUTPUTS; o++) {
    ItemStack res = r->outputs[o];
    if (res.id == ITEM_NONE || res.count == 0) continue;
    bool placed = false;
    for (int i = 0; i < outN && !placed; i++) {
      if (ItemStack_CanMerge(&tmp[i], res.id, res.count)) {
        ItemStack_Merge(&tmp[i], res.id, res.count);
        placed = true;
      }
    }
    if (!placed) return false;
  }
  if (commit)
    for (int i = 0; i < outN; i++)
      *MachineCtx_Slot(ctx, outputSlots[i]) = tmp[i];
  return true;
}

static inline bool Machine_ProcessRecipe(MachineContext *ctx, int fuelSlot, const char *fuelTag,
                                         uint32_t defaultTime) {
  if (!ctx || !ctx->def || !ctx->state) return false;
  ItemStack inputs[MAX_MACHINE_SLOTS];
  int inputSlots[MAX_MACHINE_SLOTS];
  int outputSlots[MAX_MACHINE_SLOTS];
  int inN = 0, outN = 0;
  for (int i = 0; i < ctx->def->slotCount && i < MAX_MACHINE_SLOTS; i++) {
    if (ctx->def->slots[i].role == MACHINE_SLOT_INPUT) inputSlots[inN++] = i;
    else if (ctx->def->slots[i].role == MACHINE_SLOT_OUTPUT) outputSlots[outN++] = i;
  }
  if (outN <= 0) return false;
  for (int i = 0; i < inN; i++) {
    ItemStack *s = MachineCtx_Slot(ctx, inputSlots[i]);
    inputs[i] = s ? *s : (ItemStack){0};
  }

  const Recipe *r = Recipes_MatchSlots(ctx->def->id, inputs, inN);
  if (!r) {
    if (ctx->state->progress != 0) ctx->state->progress = 0;
    return false;
  }
  if (r->energyType == RECIPE_ENERGY_EU && r->minTier > ctx->def->voltageTier) {
    if (ctx->state->progress != 0) ctx->state->progress = 0;
    return false;
  }
  if (!Machine_OutputsFit(ctx, r, outputSlots, outN, false)) return false;

  ItemStack *fuel = NULL;
  if (fuelSlot >= 0) {
    fuel = MachineCtx_Slot(ctx, fuelSlot);
    if (!fuel) return false;
  }
  if (r->energyType == RECIPE_ENERGY_NONE) {
    if (fuelTag != NULL) {
      if (!fuel || ItemStack_IsEmpty(fuel) || !Item_HasTag(fuel->id, fuelTag)) {
        if (ctx->state->progress != 0) ctx->state->progress = 0;
        return false;
      }
    }
    uint32_t fullTime = r->time > 0 ? r->time : defaultTime;
    if (fullTime == 0) fullTime = 1;
    ctx->state->progress += 1;
    if ((uint32_t)ctx->state->progress >= fullTime) {
      if (!Machine_OutputsFit(ctx, r, outputSlots, outN, true)) return false;
      ctx->state->progress = 0;
      for (int i = 0; i < inN; i++) {
        ItemStack *s = MachineCtx_Slot(ctx, inputSlots[i]);
        if (s) inputs[i] = *s;
      }
      Recipes_ConsumeSlots(r, inputs, inN);
      for (int i = 0; i < inN; i++) {
        ItemStack *s = MachineCtx_Slot(ctx, inputSlots[i]);
        if (s) *s = inputs[i];
      }
      if (fuel && fuelTag != NULL) {
        if (--fuel->count == 0) ItemStack_Clear(fuel);
      }
    }
    return true;
  }

  if (r->energyType == RECIPE_ENERGY_EU) {
    BlockEnergyStorage *e = MachineCtx_Energy(ctx, 0);
    if (!e) return false;
    int steps = VoltageTier_OverclockSteps((VoltageTier)ctx->def->voltageTier, (VoltageTier)r->minTier);
    uint64_t euPerTick64 = VoltageTier_OcEuPerTick((VoltageTier)r->minTier, steps);
    uint32_t baseTime = r->time > 0 ? r->time : defaultTime;
    uint32_t fullTime = VoltageTier_OcMinTicks(baseTime, steps);
    if (euPerTick64 == 0) euPerTick64 = r->euPerTick;
    if (euPerTick64 > UINT32_MAX) euPerTick64 = UINT32_MAX;
    uint64_t euPerTick = euPerTick64;
    if (e->amount < euPerTick) return false;
    e->amount -= euPerTick;
    ctx->state->progress += 1;
    if ((uint32_t)ctx->state->progress >= fullTime) {
      if (!Machine_OutputsFit(ctx, r, outputSlots, outN, true)) return false;
      ctx->state->progress = 0;
      for (int i = 0; i < inN; i++) {
        ItemStack *s = MachineCtx_Slot(ctx, inputSlots[i]);
        if (s) inputs[i] = *s;
      }
      Recipes_ConsumeSlots(r, inputs, inN);
      for (int i = 0; i < inN; i++) {
        ItemStack *s = MachineCtx_Slot(ctx, inputSlots[i]);
        if (s) *s = inputs[i];
      }
    }
    return true;
  }

  if (ctx->state->progress != 0) ctx->state->progress = 0;
  return false;
}

#if defined(__GNUC__)
#define MACHINE_CTOR __attribute__((constructor))
#else
#define MACHINE_CTOR
#endif

#define RVG_UNWRAP(...) __VA_ARGS__
#define REGISTER_MACHINE(NAME, BLOCK_NAME, MACHINE_DEF, BLOCK_DEF)             \
  static MachineDef NAME##_def;                                                \
  static void NAME##_tickEdit(MachineContext *ctx, void *ud) {                 \
    (void)ud;                                                                  \
    if (NAME##_def.tickFn) NAME##_def.tickFn(ctx);                            \
  }                                                                            \
  static void NAME##_tickWrap(struct World *w, int x, int y, int z,            \
                              BlockId id, uint64_t tickTime, void *def) {      \
    (void)id; (void)tickTime;                                                  \
    Machine_Edit(w, x, y, z, (const MachineDef *)def, NAME##_tickEdit, NULL);  \
  }                                                                            \
  static void NAME##_register(void) {                                          \
    NAME##_def = (MachineDef){RVG_UNWRAP MACHINE_DEF};                         \
    BlockDef _b = (BlockDef){RVG_UNWRAP BLOCK_DEF};                            \
    if (_b.name == NULL)                                                       \
      _b.name = (BLOCK_NAME);                                                  \
    if (_b.machine == NULL)                                                    \
      _b.machine = NAME##_def.id;                                              \
    if (_b.onBroken == NULL)                                                   \
      _b.onBroken = MachineOnBroken;                                           \
    if (NAME##_def.tickFn) {                                                   \
      _b.tickDef = NAME##_tickWrap;                                            \
      _b.tickDefData = &NAME##_def;                                            \
    }                                                                          \
    Block_Register(_b);                                                        \
    Machine_Register(NAME##_def);                                              \
  }                                                                            \
  MACHINE_CTOR static void NAME##_ctor(void) { NAME##_register(); }
const MachineDef *Machine_Find(const char *id);
int Machine_Count(void);
const MachineDef *Machine_Get(int index);
