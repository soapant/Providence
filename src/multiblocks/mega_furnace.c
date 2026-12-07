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

static MultiblockCell megaFlatCells[9];
static MultiblockCell megaVertCells[9];
static Multiblock megaPatterns[2];
static MultiblockSet megaSet;
static bool megaPatternsReady = false;

static void MegaInitPatterns(void) {
  if (megaPatternsReady)
    return;
  BlockId cobble = Block_FromName("Cobblestone");
  BlockId mega = Block_FromName("Mega Furnace");
  int flatCount = 0;
  int vertCount = 0;
  megaFlatCells[flatCount++] = (MultiblockCell){0, 0, 0, mega, NULL, 0, false};
  megaVertCells[vertCount++] = (MultiblockCell){0, 0, 0, mega, NULL, 0, false};
  for (int dx = -1; dx <= 1; dx++) {
    for (int dz = -1; dz <= 1; dz++) {
      if (dx == 0 && dz == 0)
        continue;
      megaFlatCells[flatCount++] =
          (MultiblockCell){dx, 0, dz, cobble, NULL, 0, false};
    }
  }
  for (int dx = -1; dx <= 1; dx++) {
    for (int dy = -1; dy <= 1; dy++) {
      if (dx == 0 && dy == 0)
        continue;
      megaVertCells[vertCount++] =
          (MultiblockCell){dx, dy, 0, cobble, NULL, 0, false};
    }
  }
  megaPatterns[0] = (Multiblock){megaFlatCells, flatCount, false};
  megaPatterns[1] = (Multiblock){megaVertCells, vertCount, false};
  megaSet = (MultiblockSet){megaPatterns, 2};
  megaPatternsReady = true;
}

static void MegaFurnaceTick(MachineContext *ctx) {
  MegaInitPatterns();
  if (!Multiblock_TickValidateSet(ctx->world, ctx->x, ctx->y, ctx->z, &megaSet,
                                  ctx->state))
    return;
  const MachineDef *furnaceDef = Machine_Find("furnace");
  if (furnaceDef != NULL)
    ctx->def = furnaceDef;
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
  MegaInitPatterns();
  if (!Multiblock_TickValidateSet(w, x, y, z, &megaSet, NULL))
    return false;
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
                  .buildGuiSlots = MegaFurnaceBuildGuiSlots, .tickFn = MegaFurnaceTick),
                 (.name = "Mega Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Mega Furnace", .tickInterval = 1,
                  .tickOnPlace = true, .onInteract = MegaFurnaceInteract));
