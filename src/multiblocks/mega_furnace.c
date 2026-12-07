#include "block.h"
#include "recipes.h"
#include "gui.h"
#include "game.h"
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
static const Multiblock megaPatterns[] = {MB_PATTERN_AO(megaFlatCells)};
static const MultiblockSet megaSet = {megaPatterns, 1};

static void MegaFurnaceTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, MEGA_FUEL_SLOT, MEGA_FUEL_TAG, 40);
}

static void MegaFurnaceBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, ItemStack *previewSlots, bool bound) {
  (void)game;
  int fx = l->contentX + 250;
  int fy = l->contentY;
  Gui_AddMachineSlot(scr, (Rectangle){(float)fx, (float)(fy + l->slotSize + l->pad), (float)l->slotSize, (float)l->slotSize}, m, MEGA_INPUT_SLOT, previewSlots, bound);
  Gui_AddMachineSlot(scr, (Rectangle){(float)fx, (float)(fy + 2 * (l->slotSize + l->pad)), (float)l->slotSize, (float)l->slotSize}, m, MEGA_FUEL_SLOT, previewSlots, bound);
  Gui_AddMachineSlot(scr, (Rectangle){(float)(fx + l->slotSize + l->pad + 20), (float)(fy + l->slotSize + l->pad + 30), (float)l->slotSize, (float)l->slotSize}, m, MEGA_OUTPUT_SLOT, previewSlots, bound);
}

static bool MegaFurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  return Gui_OpenMachine(game, w, x, y, z, Machine_Find("mega_furnace"));
}

REGISTER_MACHINE(mega_furnace, "Mega Furnace",
                 (.id = "mega_furnace", .name = "Mega Furnace", .inputSlots = 1,
                  .outputSlots = 1, .slotCount = 3,
                  .slots =
                      {
                          [MEGA_INPUT_SLOT] = {.role = MACHINE_SLOT_INPUT},
                          [MEGA_FUEL_SLOT] = {.role = MACHINE_SLOT_AUX,
                                                 .acceptTag = MEGA_FUEL_TAG},
                          [MEGA_OUTPUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT,
                                                   .takeOnly = true},
                      },
                  .buildGuiSlots = MegaFurnaceBuildGuiSlots, .tickFn = MegaFurnaceTick,
                  .multiblock = &megaSet, .recipeId = "furnace"),
                 (.name = "Mega Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Mega Furnace", .tickInterval = 1,
                  .tickOnPlace = true, .onInteract = MegaFurnaceInteract));
