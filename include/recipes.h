#pragma once
#include <stdbool.h>
#include <string.h>
#include <stdint.h>
#include "items.h"
#include "providence.h"
#include "block.h"
#include "world.h"
#include "energy_tier.h"
#include "multiblock.h"

struct World;
struct BlockState;
struct GameState;
struct GuiScreen;
struct GuiLayout;

#define RECIPE_MACHINE_NAME_MAX 32
#define RECIPE_TAG_LEN 32

#define RECIPE_MACHINE_CRAFTING_TABLE "crafting_table"

typedef enum RecipeEnergyType {
  RECIPE_ENERGY_NONE = 0,
  RECIPE_ENERGY_EU = 1,
} RecipeEnergyType;

typedef enum IngredientKind {
  INGREDIENT_ITEM = 0,
  INGREDIENT_TAG = 1,
  INGREDIENT_FLUID = 2,
} IngredientKind;

typedef struct {
  uint8_t kind;
  ItemId item;
  FluidId fluid;
  uint64_t amount;
  int tagCount;
  char (*tags)[RECIPE_TAG_LEN];
} Ingredient;

typedef struct {
  char machine[RECIPE_MACHINE_NAME_MAX];
  bool shaped;
  Ingredient *inputs;
  int inputCount;
  Ingredient *outputs;
  int outputCount;
  uint8_t *outputChance;
  unsigned int time;
  RecipeEnergyType energyType;
  uint32_t euPerTick;
  uint8_t minTier;
  uint8_t techTier;
} Recipe;

static inline bool Ingredient_IsEmpty(const Ingredient *ing) {
  return ing == NULL || ing->amount == 0;
}

static inline bool Ingredient_MatchesItem(const Ingredient *ing, ItemId id) {
  if (ing == NULL || id == ITEM_NONE)
    return false;
  if (ing->kind == INGREDIENT_ITEM)
    return ing->item == id;
  if (ing->kind == INGREDIENT_TAG)
    for (int i = 0; i < ing->tagCount; i++)
      if (Item_HasTag(id, ing->tags[i]))
        return true;
  return false;
}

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
  uint8_t sides;
} MachineSlot;

#define MACHINE_FULL_TIME_KEY "__fullTime"
#define MACHINE_SLOTS(...) ((MachineSlot[]){__VA_ARGS__})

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
  VoltageTier tier;
  bool hasTier;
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
  MachineSlot *slots;
  bool hasProvidenceSlot;
  int fluidTankCount;
  MachineFluidTankDef fluidTanks[BLOCK_FLUID_TANKS_MAX];
  int energyStorageCount;
  MachineEnergyStorageDef energyStorages[BLOCK_ENERGY_STORAGES_MAX];
  MachineKind kind;
  uint8_t voltageTier;
  MachineBuildGuiSlotsFn buildGuiSlots;
  MachineBuildGuiSlotsFn buildGuiExtras;
  MachineTickFn tickFn;
  const MultiblockSet *multiblock;
  const char *recipeId;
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
void Recipes_LoadFileAppend(const char *path);
int Recipes_Count(void);
const Recipe *Recipes_Get(int index);
Recipe *Recipes_GetMutable(int index);
const Recipe *Recipes_MatchShaped(const char *machine, const ItemStack *inputs,
                                  int inputCount);
const Recipe *Recipes_MatchShapeless(const char *machine,
                                     const ItemStack *inputs, int inputCount);
const Recipe *Recipes_Match(const char *machine, const ItemStack *inputs,
                            int inputCount);
void Recipes_Consume(const Recipe *recipe, ItemStack *inputs, int inputCount);
void Recipes_ConsumeProvidence(const Recipe *recipe, ItemStack *inputs,
                               int inputCount, uint32_t multMilli,
                               int32_t *carry);
const Recipe *Recipes_MatchSlots(const char *machine, const ItemStack *slots,
                                 int slotCount);
const Recipe *Recipes_MatchExtended(const char *machine, const ItemStack *items,
                                    int itemCount, const FluidStack *fluids,
                                    int fluidCount);
void Recipes_ConsumeSlots(const Recipe *recipe, ItemStack *slots,
                          int slotCount);
const Ingredient *Recipe_Output(const Recipe *recipe);
ItemId Recipe_FindItemForTag(const char *tag);
int Recipes_FindByOutput(ItemId id, int *outIndices, int max);
int Recipes_FindByInput(ItemId id, int *outIndices, int max);

static inline bool Ingredient_ToStack(const Ingredient *ing, ItemStack *out) {
  if (out)
    *out = (ItemStack){0};
  if (ing == NULL || out == NULL || ing->amount == 0)
    return false;
  out->count = ing->amount;
  if (ing->kind == INGREDIENT_ITEM) {
    out->id = ing->item;
    return true;
  }
  if (ing->kind == INGREDIENT_TAG) {
    for (int i = 0; i < ing->tagCount; i++) {
      ItemId id = Recipe_FindItemForTag(ing->tags[i]);
      if (id != ITEM_NONE) {
        out->id = id;
        return true;
      }
    }
    out->count = 0;
    return false;
  }
  if (ing->kind == INGREDIENT_FLUID) {
    for (ItemId i = 1; i < Item_Count(); i++) {
      Item *it = Item_Get(i);
      if (it != NULL && it->fluidCapacity > 0) {
        out->id = i;
        out->count = 1;
        out->fluidId = ing->fluid;
        out->fluidAmount = ing->amount;
        return true;
      }
    }
    out->count = 0;
    return false;
  }
  out->count = 0;
  return false;
}

void Machines_Init(void);
bool Machine_Register(MachineDef def);
bool Machine_SlotAccept(const MachineDef *m, int slot, ItemId id,
                        uint64_t count);
const MachineSlot *Machine_Slot(const MachineDef *m, int slot);
int MachineCtx_GetProgress(MachineContext *ctx);
void MachineCtx_SetProgress(MachineContext *ctx, int progress);
uint64_t Machine_GenerateEu(MachineContext *ctx, int storage, uint64_t baseEu);
ItemStack *MachineCtx_Slot(MachineContext *ctx, int slot);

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

static inline const Recipe *Machine_FindRecipe(const MachineContext *ctx, const ItemStack *inputs, int inputCount,
                                               RecipeEnergyType energyType) {
  if (!ctx || !ctx->def) return NULL;
  const Recipe *r = Recipes_MatchSlots(ctx->def->id, inputs, inputCount);
  if (!r) return NULL;
  if (r->energyType != energyType) return NULL;
  if (!World_TechUnlocked(ctx->world, r->techTier)) return NULL;
  if (energyType == RECIPE_ENERGY_EU) {
    if (r->minTier > (uint8_t)Machine_EffectiveTier(ctx)) return NULL;
  }
  return r;
}

static inline bool Machine_CanOutputRecipe(const Recipe *r, const ItemStack *output) {
  const Ingredient *res = Recipe_Output(r);
  ItemStack st;
  if (res == NULL || res->amount == 0 || !Ingredient_ToStack(res, &st))
    return false;
  return ItemStack_CanMerge(output, st.id, st.count);
}

static inline BlockEnergyStorage *MachineCtx_Energy(MachineContext *ctx, int storage) {
  if (!ctx || !ctx->state || !ctx->def) return NULL;
  if (storage < 0 || storage >= ctx->def->energyStorageCount) return NULL;
  if (storage >= ctx->state->energyCount) return NULL;
  return &ctx->state->energy[storage];
}

bool Machine_ProcessRecipe(MachineContext *ctx, int fuelSlot, const char *fuelTag,
                           uint32_t defaultTime);

#if defined(__GNUC__)
#define MACHINE_CTOR __attribute__((constructor))
#else
#define MACHINE_CTOR
#endif

#define RVG_UNWRAP(...) __VA_ARGS__
const MachineDef *Machine_Find(const char *id);
int Machine_FindIndex(const char *id);
int Machine_Count(void);
const MachineDef *Machine_Get(int index);
#define REGISTER_MACHINE(NAME, BLOCK_NAME, MACHINE_DEF, BLOCK_DEF)             \
  static MachineDef NAME##_def = {RVG_UNWRAP MACHINE_DEF};                     \
  static int NAME##_machineIndex = -1;                                          \
  static void NAME##_tickEdit(MachineContext *ctx, void *ud) {                 \
    (void)ud;                                                                  \
    if (NAME##_def.multiblock &&                                               \
        !Multiblock_TickValidateSet(ctx->world, ctx->x, ctx->y, ctx->z,        \
                                    NAME##_def.multiblock, ctx->state))        \
      return;                                                                  \
    if (NAME##_def.multiblock)                                                 \
      Multiblock_PumpBuses(ctx->world, ctx->x, ctx->y, ctx->z,                 \
                           NAME##_def.multiblock, ctx->state);                 \
    if (NAME##_def.tickFn) NAME##_def.tickFn(ctx);                            \
    if (NAME##_def.multiblock)                                                 \
      Multiblock_PumpBuses(ctx->world, ctx->x, ctx->y, ctx->z,                 \
                           NAME##_def.multiblock, ctx->state);                 \
  }                                                                            \
  static BlockInteractFn NAME##_interactFn;                                    \
  static bool NAME##_interactWrap(struct World *w, int x, int y, int z,        \
                                  struct GameState *game) {                    \
    if (NAME##_def.multiblock &&                                               \
        !Multiblock_TickValidateSet(w, x, y, z, NAME##_def.multiblock, NULL))  \
      return false;                                                            \
    return NAME##_interactFn(w, x, y, z, game);                                \
  }                                                                            \
  static void NAME##_tickWrap(struct World *w, int x, int y, int z,            \
                              BlockId id, uint64_t tickTime, void *def) {      \
    (void)id; (void)tickTime; (void)def;                                        \
    Machine_Edit(w, x, y, z, Machine_Get(NAME##_machineIndex),                 \
                 NAME##_tickEdit, NULL);                                       \
  }                                                                            \
  static void NAME##_register(void) {                                          \
    BlockDef _b = (BlockDef){RVG_UNWRAP BLOCK_DEF};                            \
    if (_b.name == NULL)                                                       \
      _b.name = (BLOCK_NAME);                                                  \
    if (_b.machine == NULL)                                                    \
      _b.machine = NAME##_def.id;                                              \
    if (_b.onBroken == NULL)                                                   \
      _b.onBroken = MachineOnBroken;                                           \
    if (NAME##_def.tickFn) {                                                   \
      _b.tickDef = NAME##_tickWrap;                                            \
      _b.tickDefData = NULL;                                                   \
    }                                                                          \
    if (NAME##_def.multiblock && _b.onInteract) {                              \
      NAME##_interactFn = _b.onInteract;                                       \
      _b.onInteract = NAME##_interactWrap;                                     \
    }                                                                          \
    BlockId _bid = Block_Register(_b);                                         \
    Machine_Register(NAME##_def);                                              \
    NAME##_machineIndex = Machine_FindIndex(NAME##_def.id);                     \
    {                                                                          \
      const char *_icon = _b.tex[3];                                           \
      if (_icon == NULL ||                                                     \
          (_b.tex[2] != NULL && strcmp(_icon, _b.tex[2]) == 0))               \
        _icon = _b.tex[1] ? _b.tex[1] : _b.tex[0];                             \
      ItemDef _idef = {0};                                                     \
      _idef.name = _b.name;                                                    \
      _idef.displayName =                                                    \
          NAME##_def.name[0] ? NAME##_def.name : _b.name;                      \
      _idef.icon = _icon;                                                      \
      _idef.maxStack = 64;                                                     \
      _idef.type = ITEM_TYPE_BLOCK;                                            \
      _idef.blockId = _bid;                                                    \
      Item_Register(_idef);                                                    \
    }                                                                          \
  }                                                                            \
  MACHINE_CTOR static void NAME##_ctor(void) { NAME##_register(); }
