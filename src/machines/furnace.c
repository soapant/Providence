#include "block.h"
#include "recipes.h"
#include "gui.h"
#include "game.h"
#include "items.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FURNACE_INPUT_SLOT 0
#define FURNACE_FUEL_SLOT 1
#define FURNACE_OUTPUT_SLOT 2
#define FURNACE_FUEL_TAG "fuel"
#define FURNACE_TIME 40

static void FurnaceTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, FURNACE_FUEL_SLOT, FURNACE_FUEL_TAG, FURNACE_TIME);
}

static void FurnaceBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, ItemStack *previewSlots, bool bound) {
  (void)game;
  int fx = l->contentX + 250;
  int fy = l->contentY;
  Gui_AddMachineSlot(scr, (Rectangle){(float)fx, (float)(fy + l->slotSize + l->pad), (float)l->slotSize, (float)l->slotSize}, m, FURNACE_INPUT_SLOT, previewSlots, bound);
  Gui_AddMachineSlot(scr, (Rectangle){(float)fx, (float)(fy + 2 * (l->slotSize + l->pad)), (float)l->slotSize, (float)l->slotSize}, m, FURNACE_FUEL_SLOT, previewSlots, bound);
  Gui_AddMachineSlot(scr, (Rectangle){(float)(fx + l->slotSize + l->pad + 20), (float)(fy + l->slotSize + l->pad + 30), (float)l->slotSize, (float)l->slotSize}, m, FURNACE_OUTPUT_SLOT, previewSlots, bound);
}

static bool FurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  return Gui_OpenMachine(game, w, x, y, z, Machine_Find("furnace"));
}

REGISTER_MACHINE(furnace, "Furnace",
                 (.id = "furnace", .name = "Furnace", .inputSlots = 1,
                  .outputSlots = 1, .slotCount = 3,
                  .slots =
                      {
                          [FURNACE_INPUT_SLOT] = {.role = MACHINE_SLOT_INPUT},
                          [FURNACE_FUEL_SLOT] = {.role = MACHINE_SLOT_AUX,
                                                 .acceptTag = FURNACE_FUEL_TAG},
                          [FURNACE_OUTPUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT,
                                                   .takeOnly = true},
                      },
                  .buildGuiSlots = FurnaceBuildGuiSlots, .tickFn = FurnaceTick),
                 (.name = "Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Furnace", .tickInterval = 1,
                  .tickOnPlace = true, .onInteract = FurnaceInteract));
