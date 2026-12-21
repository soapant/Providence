#include "block.h"
#include "energy_tier.h"
#include "machines.h"
#include "module_init.h"
#include "multiblock.h"
#include <stdint.h>

#define LCR_RECIPE_ID "chemical_reactor"

static MachineSlot lcrSlots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static MultiblockCell lcrCells[] = {
    MB_CELL_NAME(0, 0, 0, "Large Chemical Reactor"),
    MB_CELL_NAME(-1, -1, 0, "Chemical Casing"),
    MB_CELL_NAME(0, -1, 0, "Chemical Casing"),
    MB_CELL_NAME(1, -1, 0, "Chemical Casing"),
    MB_CELL_NAME(-1, 0, 0, "Chemical Casing"),
    MB_CELL_NAME(1, 0, 0, "Chemical Casing"),
    MB_CELL_NAME(-1, 1, 0, "Chemical Casing"),
    MB_CELL_NAME(0, 1, 0, "Chemical Casing"),
    MB_CELL_NAME(1, 1, 0, "Chemical Casing"),
    MB_CELL_NAME(-1, -1, -1, "Chemical Casing"),
    MB_CELL_NAME(0, -1, -1, "Chemical Casing"),
    MB_CELL_NAME(1, -1, -1, "Chemical Casing"),
    MB_CELL_NAME(-1, 0, -1, "Chemical Casing"),
    MB_CELL_NAME(1, 0, -1, "Chemical Casing"),
    MB_CELL_NAME(-1, 1, -1, "Chemical Casing"),
    MB_CELL_NAME(0, 1, -1, "Chemical Casing"),
    MB_CELL_NAME(1, 1, -1, "Chemical Casing"),
    MB_CELL_NAME(-1, -1, -2, "Chemical Casing"),
    MB_CELL_NAME(0, -1, -2, "Chemical Casing"),
    MB_CELL_NAME(1, -1, -2, "Chemical Casing"),
    MB_CELL_NAME(-1, 0, -2, "Chemical Casing"),
    MB_CELL_NAME(0, 0, -2, "Chemical Casing"),
    MB_CELL_NAME(1, 0, -2, "Chemical Casing"),
    MB_CELL_NAME(-1, 1, -2, "Chemical Casing"),
    MB_CELL_NAME(0, 1, -2, "Chemical Casing"),
    MB_CELL_NAME(1, 1, -2, "Chemical Casing"),
};

static Multiblock lcrPatterns[] = {MB_PATTERN(lcrCells)};
static MultiblockSet lcrSet = {lcrPatterns, 1};

static void LargeChemicalReactorTick(MachineContext *ctx) {
  uint32_t time = ctx->def != NULL && ctx->def->defaultTime > 0
                      ? ctx->def->defaultTime
                      : 200;
  Machine_ProcessRecipe(ctx, -1, NULL, time);
}

static MachineDef lcrDef = {
    .id = "large_chemical_reactor",
    .name = "Large Chemical Reactor",
    .inputSlots = 2,
    .outputSlots = 2,
    .slotCount = 4,
    .slots = lcrSlots,
    .fluidTankCount = 6,
    .fluidTanks =
        {
            {.input = true},
            {.input = true},
            {.input = true},
            {.output = true},
            {.output = true},
            {.output = true},
        },
    .energyStorageCount = 1,
    .energyStorages[0].input = true,
    .kind = MACHINE_KIND_EU_CONSUMER,
    .voltageTier = VOLT_LV,
    .multiblock = &lcrSet,
    .recipeId = LCR_RECIPE_ID,
    .defaultTime = 200,
    .tickFn = LargeChemicalReactorTick,
};

static void LargeChemicalReactorInit(void) {
  BlockDef b = {0};
  b.name = "Large Chemical Reactor";
  b.casingBlock = "Chemical Casing";
  b.overlayTex = "assets/block/machines/chemical_reactor_overlay.png";
  b.solid = true;
  b.minTier = VOLT_LV;
  b.drop = "Large Chemical Reactor";
  b.onInteract = MachineInteractDefault;
  Machine_RegisterBlock(&lcrDef, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LargeChemicalReactorInit);
