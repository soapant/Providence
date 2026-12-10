#include "block.h"
#include "recipes.h"
#include "machines.h"
#include "items.h"
#include "world.h"
#include "multiblock.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MEGA_INPUT_SLOT 0
#define MEGA_FUEL_SLOT 1
#define MEGA_OUTPUT_SLOT 2
#define MEGA_FUEL_TAG "fuel"

static const MultiblockCell megaFlatCells[] = {
    MB_CELL_NAME(0, 0, 0, "Mega Furnace"),
    MB_CELL_NAME(-1, 0, -1, "Cobblestone"),
    MB_CELL_NAME(0, 0, -1, "Cobblestone"),
    MB_CELL_NAME(1, 0, -1, "Cobblestone"),
    MB_CELL_NAME(-1, 0, 0, "Cobblestone"),
    MB_CELL_NAME(1, 0, 0, "Cobblestone"),
    MB_CELL_NAME(-1, 0, 1, "Cobblestone"),
    MB_CELL_NAME(0, 0, 1, "Cobblestone"),
    MB_CELL_NAME(1, 0, 1, "Cobblestone"),
};
static const Multiblock megaPatterns[] = {MB_PATTERN_AO_MAX(megaFlatCells, 8)};
static const MultiblockSet megaSet = {megaPatterns, 1};

static void MegaFurnaceTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, MEGA_FUEL_SLOT, MEGA_FUEL_TAG, 40);
}

REGISTER_MACHINE(mega_furnace, "Mega Furnace",
                 (.id = "mega_furnace", .name = "Mega Furnace", .inputSlots = 1,
                  .outputSlots = 1, .slotCount = 3,
                  .slots =
                      MACHINE_SLOTS(
                          [MEGA_INPUT_SLOT] = {.role = MACHINE_SLOT_INPUT},
                          [MEGA_FUEL_SLOT] = {.role = MACHINE_SLOT_AUX,
                                                 .acceptTag = MEGA_FUEL_TAG},
                          [MEGA_OUTPUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT,
                                                   .takeOnly = true},
                      ),
                  .tickFn = MegaFurnaceTick,
                  .multiblock = &megaSet, .recipeId = "furnace"),
                 (.name = "Mega Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Mega Furnace", .tickInterval = 1,
                  .tickOnPlace = true));
