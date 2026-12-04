#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "items.h"
#include "block.h"
#include "world.h"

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
#define RECIPE_MACHINE_FURNACE "furnace"

typedef struct {
  char machine[RECIPE_MACHINE_NAME_MAX];
  bool shaped;
  ItemStack inputs[RECIPE_MAX_INPUTS];
  ItemStack outputs[RECIPE_MAX_OUTPUTS];
  unsigned int time;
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
                                    ItemId id, uint8_t count);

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
} MachineFluidTankDef;

typedef struct MachineEnergyStorageDef {
  uint32_t capacity;
  uint32_t maxReceive;
  uint32_t maxExtract;
  bool input;
  bool output;
} MachineEnergyStorageDef;

typedef struct MachineDef MachineDef;
typedef void (*MachineBuildGuiSlotsFn)(struct GuiScreen *scr, struct GuiLayout *l,
                                       struct GameState *game, const MachineDef *m,
                                       ItemStack *previewSlots, bool bound);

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
  MachineBuildGuiSlotsFn buildGuiSlots;
} MachineDef;

void Recipes_Init(void);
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
                        uint8_t count);
const MachineSlot *Machine_Slot(const MachineDef *m, int slot);
struct BlockState *Machine_EnsureState(struct World *w, int x, int y, int z,
                                       const MachineDef *m);
ItemStack *Machine_StateSlot(struct BlockState *st, const MachineDef *m,
                             int slot);

#if defined(__GNUC__)
#define MACHINE_CTOR __attribute__((constructor))
#else
#define MACHINE_CTOR
#endif

#define RVG_UNWRAP(...) __VA_ARGS__
#define REGISTER_MACHINE(NAME, BLOCK_NAME, MACHINE_DEF, BLOCK_DEF)             \
  static void NAME##_register(void) {                                          \
    MachineDef _m = (MachineDef){RVG_UNWRAP MACHINE_DEF};                      \
    BlockDef _b = (BlockDef){RVG_UNWRAP BLOCK_DEF};                            \
    if (_b.name == NULL)                                                       \
      _b.name = (BLOCK_NAME);                                                  \
    if (_b.machine == NULL)                                                    \
      _b.machine = _m.id;                                                      \
    if (_b.onBroken == NULL)                                                   \
      _b.onBroken = MachineOnBroken;                                           \
    Block_Register(_b);                                                        \
    Machine_Register(_m);                                                      \
  }                                                                            \
  MACHINE_CTOR static void NAME##_ctor(void) { NAME##_register(); }
const MachineDef *Machine_Find(const char *id);
int Machine_Count(void);
const MachineDef *Machine_Get(int index);
