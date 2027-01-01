#pragma once
#include "recipes.h"
#include "module_init.h"
#include "providence.h"
#include "block.h"
#include "world.h"
#include "capability.h"
#include "energy_tier.h"
#include "multiblock.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

struct GameState;
struct GuiScreen;
struct GuiLayout;

typedef enum MachineSlotRole {
  MACHINE_SLOT_INPUT = 0,
  MACHINE_SLOT_OUTPUT = 1,
  MACHINE_SLOT_AUX = 2,
  MACHINE_SLOT_NONCONSUMABLE = 3,
  MACHINE_SLOT_NONE = 4,
} MachineSlotRole;

struct MachineDef;
typedef bool (*MachineSlotAcceptFn)(const struct MachineDef *m, int slot,
                                    ItemId id, U128 count);

typedef struct MachineSlot {
  MachineSlotRole role;
  const char *acceptTag;
  MachineSlotAcceptFn accept;
  int max;
  bool takeOnly;
  uint8_t sides;
} MachineSlot;

#define MACHINE_MODE_MAX 64
#define MACHINE_RECIPE_IDS_MAX 4

#define MACHINE_SLOTS(...) ((MachineSlot[]){__VA_ARGS__})

#define MACHINE_SLOT_IN {.role = MACHINE_SLOT_INPUT}
#define MACHINE_SLOT_OUT {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true}
#define MACHINE_SLOT_END {.role = MACHINE_SLOT_NONE}

typedef struct MachineFluidTankDef {
  U128 capacity;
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
  VoltageTier tier;
  bool hasTier;
} MachineEnergyStorageDef;

typedef struct MachineDef MachineDef;
typedef struct MachineContext MachineContext;
typedef void (*MachineBuildGuiSlotsFn)(struct GuiScreen *scr,
                                       struct GuiLayout *l,
                                       struct GameState *game,
                                       const MachineDef *m,
                                       ItemStack *previewSlots, bool bound);

typedef void (*MachineTickFn)(MachineContext *ctx);

typedef struct {
  uint8_t kind;
  uint16_t id;
  uint32_t perSecondMilli;
  uint8_t chance;
} MachineOutputRate;

typedef void (*MachineDrawFn)(struct GuiScreen *screen, const MachineDef *m);

typedef void (*MachineGuiDrawFn)(struct GuiScreen *screen, void *user);

typedef enum MachineProvidenceSlot {
  MACHINE_PROVIDENCE_SLOT_AUTO = 0,
  MACHINE_PROVIDENCE_SLOT_ALWAYS = 1,
  MACHINE_PROVIDENCE_SLOT_NEVER = 2,
} MachineProvidenceSlot;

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
  MachineSlot *slots;
  MachineProvidenceSlot providenceSlot;
  int fluidTankCount;
  MachineFluidTankDef fluidTanks[BLOCK_FLUID_TANKS_MAX];
  int energyStorageCount;
  MachineEnergyStorageDef energyStorages[BLOCK_ENERGY_STORAGES_MAX];
  MachineKind kind;
  uint8_t voltageTier;
  MachineBuildGuiSlotsFn buildGuiSlots;
  MachineBuildGuiSlotsFn buildGuiExtras;
  MachineTickFn tickFn;
  MachineDrawFn onDraw;
  MachineGuiDrawFn drawOverride;
  const MultiblockSet *multiblock;
  const char *recipeId;
  const char *extraRecipeIds[MACHINE_RECIPE_IDS_MAX];
  int extraRecipeIdCount;
  uint32_t defaultTime;
  bool noRecipeOverlay;
  int parallelCapacity;
} MachineDef;

static inline int Machine_RecipeIdCount(const MachineDef *m) {
  if (m == NULL)
    return 0;
  int extra = m->extraRecipeIdCount < MACHINE_RECIPE_IDS_MAX
                  ? m->extraRecipeIdCount
                  : MACHINE_RECIPE_IDS_MAX;
  return extra + 1;
}

static inline const char *Machine_RecipeIdAt(const MachineDef *m, int index) {
  if (m == NULL || index < 0)
    return NULL;
  if (index == 0)
    return m->recipeId;
  if (index - 1 >= m->extraRecipeIdCount || index > MACHINE_RECIPE_IDS_MAX)
    return NULL;
  return m->extraRecipeIds[index - 1];
}

typedef struct MachineContext {
  struct World *world;
  int x, y, z;
  struct BlockState *state;
  const MachineDef *def;
} MachineContext;

bool MachineInteractDefault(struct World *w, int x, int y, int z,
                            struct GameState *game);

#define MACHINE_DEFAULT_TANK_CAPACITY 4000u

static inline uint32_t MachineTankCapacity(const MachineFluidTankDef *tank) {
  return tank != NULL && tank->capacity > 0 ? tank->capacity
                                            : MACHINE_DEFAULT_TANK_CAPACITY;
}

static inline bool Machine_HasProvidenceSlot(const MachineDef *m) {
  return m != NULL && m->providenceSlot == MACHINE_PROVIDENCE_SLOT_ALWAYS;
}

bool Machine_Edit(struct World *w, int x, int y, int z, const MachineDef *m,
                  void (*fn)(MachineContext *ctx, void *ud), void *ud);

void Machines_Init(void);
void Machines_Shutdown(void);
bool Machine_Register(MachineDef def);
BlockId Machine_RegisterBlock(MachineDef *m, BlockDef *b, const char *iconTex);
bool Machine_SlotAccept(const MachineDef *m, int slot, ItemId id, U128 count);

typedef enum {
  MACHINE_STATUS_NONE = 0,
  MACHINE_STATUS_RUNNING,
  MACHINE_STATUS_NO_RECIPE,
  MACHINE_STATUS_NO_POWER,
  MACHINE_STATUS_NO_FUEL,
  MACHINE_STATUS_OUTPUT_FULL,
} MachineStatus;

const char *Machine_StatusName(int status);
const char *Machine_StatusColor(int status);
int Machine_GetOutputRates(MachineContext *ctx, MachineOutputRate *out,
                           int max);
U128 Machine_RecipeEuPerTick(MachineContext *ctx, const Recipe *r,
                             int parallel);
void Machine_ResetTrackedProduction(struct World *world, int x, int y, int z);
void Machine_RunTrackedTick(MachineContext *ctx, const MachineDef *m);

typedef enum {
  MACHINE_PROV_EU = 0,
  MACHINE_PROV_INPUT,
  MACHINE_PROV_OUTPUT,
  MACHINE_PROV_TIME,
} MachineProvidenceMult;

uint64_t Machine_ApplyProvidence(MachineContext *ctx, uint64_t amount,
                                 MachineProvidenceMult mult);
const MachineSlot *Machine_Slot(const MachineDef *m, int slot);
int Machine_SideIoMode(struct World *w, int x, int y, int z, BlockDir side);
bool Machine_CycleSideIo(struct World *w, int x, int y, int z, BlockDir side);
void Machine_AutoIo(struct World *w, int x, int y, int z, const MachineDef *m);
int MachineCtx_GetProgress(MachineContext *ctx);
void MachineCtx_SetProgress(MachineContext *ctx, int progress);
U128 Machine_GenerateEu(MachineContext *ctx, int storage, U128 baseEu);
U128 Machine_ParallelScaleEu(const MachineContext *ctx, U128 euPerTick);
U128 Machine_BurnFluidEu(MachineContext *ctx, int tank, U128 euPerTick);
bool Machine_PayEu(MachineContext *ctx, U128 eu);
bool Machine_TickCycle(MachineContext *ctx, uint32_t fallbackCycle, bool useEu);

typedef struct MachinePowerOpts {
  bool useEu;
  int fuelSlot;
  const char *fuelTag;
  const char *burnKey;
  uint32_t fallbackBurn;
} MachinePowerOpts;

bool Machine_TickPowered(MachineContext *ctx, uint32_t fallbackCycle,
                         const MachinePowerOpts *power);
#define MACHINE_POWER_EU (&(MachinePowerOpts){.useEu = true})
#define MACHINE_POWER_BURNER(fuelSlot_, fuelTag_, burnKey_, fallbackBurn_)     \
  (&(MachinePowerOpts){.useEu = false,                                         \
                       .fuelSlot = (fuelSlot_),                                \
                       .fuelTag = (fuelTag_),                                  \
                       .burnKey = (burnKey_),                                  \
                       .fallbackBurn = (fallbackBurn_)})
ItemStack *Machine_OutputSlot(MachineContext *ctx, int idx, ItemId out);
void Machine_ProduceItem(MachineContext *ctx, int slotIdx, ItemId out,
                         U128 yield);
ItemStack *MachineCtx_Slot(MachineContext *ctx, int slot);
bool Machine_SideConfigured(World *world, int x, int y, int z, BlockDir side);
bool Machine_AcceptsItem(World *world, int x, int y, int z, BlockDir side,
                         ItemStack item, ItemCapability *outCap, int *outSlot);

static inline VoltageTier Machine_EffectiveTier(const MachineContext *ctx) {
  if (!ctx || !ctx->def)
    return VOLT_ULV;
  VoltageTier tier = (VoltageTier)ctx->def->voltageTier;
  if (ctx->state != NULL) {
    int32_t mbTier = BlockState_GetInt(ctx->state, BLOCK_MB_TIER_KEY, -1);
    if (mbTier >= 0 && mbTier < VOLT_COUNT)
      tier = (VoltageTier)mbTier;
  }
  return tier;
}

static inline bool Machine_PerfectOverclock(const MachineContext *ctx) {
  if (!ctx || ctx->state == NULL)
    return false;
  return BlockState_GetInt(ctx->state, BLOCK_MB_PERFECT_OC_KEY, 0) != 0;
}

static inline int Machine_Parallel(const MachineContext *ctx) {
  if (!ctx || ctx->state == NULL)
    return 0;
  int32_t par = BlockState_GetInt(ctx->state, BLOCK_MB_PARALLEL_KEY, 0);
  return par > 0 ? (int)par : 0;
}

static inline uint8_t Machine_Providence(const MachineContext *ctx) {
  uint8_t grade = 0;
  if (!ctx || ctx->state == NULL)
    return 0;
  int32_t mbGrade = BlockState_GetInt(ctx->state, BLOCK_MB_PROVIDENCE_KEY, 0);
  if (mbGrade > 0 && mbGrade < 256)
    grade = (uint8_t)mbGrade;
  if (ctx->def != NULL) {
    for (int i = 0; i < ctx->def->slotCount && i < ctx->state->slotCount; i++) {
      ItemStack s = ctx->state->slots[i];
      if (s.id == ITEM_NONE || s.count == 0)
        continue;
      if (Item_HasTag(s.id, "providence_core")) {
        int coreGrade = Providence_GradeFromName(Item_Get(s.id)->name);
        if (coreGrade > grade)
          grade = (uint8_t)coreGrade;
      }
    }
  }
  return grade;
}

static inline bool Machine_CanOutputRecipe(const Recipe *r,
                                           const ItemStack *output) {
  const Ingredient *res = Recipe_Output(r);
  ItemStack st;
  if (res->amount == 0 || !Ingredient_ToStack(res, &st))
    return false;
  return ItemStack_CanMerge(output, st.id, st.count);
}

static inline BlockEnergyStorage *MachineCtx_Energy(MachineContext *ctx,
                                                    int storage) {
  if (!ctx || !ctx->state || !ctx->def)
    return NULL;
  if (storage < 0 || storage >= ctx->def->energyStorageCount)
    return NULL;
  if (storage >= ctx->state->energyCount)
    return NULL;
  return &ctx->state->energy[storage];
}

bool Machine_ProcessRecipe(MachineContext *ctx, int fuelSlot,
                           const char *fuelTag, uint32_t defaultTime);

#define RVG_UNWRAP(...) __VA_ARGS__
const MachineDef *Machine_Find(const char *id);
int Machine_FindIndex(const char *id);
int Machine_Count(void);
const MachineDef *Machine_Get(int index);
#define REGISTER_MACHINE(NAME, BLOCK_NAME, MACHINE_DEF, BLOCK_DEF)             \
  static MachineDef NAME##_def = {RVG_UNWRAP MACHINE_DEF};                     \
  static void NAME##_register(void) {                                          \
    BlockDef _b = (BlockDef){RVG_UNWRAP BLOCK_DEF};                            \
    if (_b.name == NULL)                                                       \
      _b.name = (BLOCK_NAME);                                                  \
    Machine_RegisterBlock(&NAME##_def, &_b, NULL);                             \
  }                                                                            \
  REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, NAME##_register);
