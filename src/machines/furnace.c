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

static void FurnaceTickEdit(MachineContext *ctx, void *ud) {
  (void)ud;
  ItemStack *in = MachineCtx_Slot(ctx, FURNACE_INPUT_SLOT);
  ItemStack *fuel = MachineCtx_Slot(ctx, FURNACE_FUEL_SLOT);
  ItemStack *out = MachineCtx_Slot(ctx, FURNACE_OUTPUT_SLOT);
  if (!in || !fuel || !out) return;

  const Recipe *r = Recipes_MatchSlots(RECIPE_MACHINE_FURNACE, in, 1);
  bool fuelOk = !ItemStack_IsEmpty(fuel) && Item_HasTag(fuel->id, FURNACE_FUEL_TAG);
  const ItemStack *res = Recipe_Output(r);
  bool canOutput = r && ItemStack_CanMerge(out, res->id, res->count);

  if (r && fuelOk && canOutput) {
    unsigned int time = r->time > 0 ? r->time : FURNACE_TIME;
    int prog = MachineCtx_GetProgress(ctx) + 1;
    if ((unsigned int)prog >= time) {
      MachineCtx_SetProgress(ctx, 0);
      Recipes_ConsumeSlots(r, in, 1);
      if (--fuel->count == 0) ItemStack_Clear(fuel);
      ItemStack_Merge(out, res->id, res->count);
    } else {
      MachineCtx_SetProgress(ctx, prog);
    }
  } else if (MachineCtx_GetProgress(ctx) != 0) {
    MachineCtx_SetProgress(ctx, 0);
  }
}

static void FurnaceTick(struct World *w, int x, int y, int z, BlockId id, uint64_t tickTime, const MachineDef *m) {
  (void)id; (void)tickTime;
  Machine_Edit(w, x, y, z, m, FurnaceTickEdit, NULL);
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
  return Gui_OpenMachine(game, w, x, y, z, Machine_Find(RECIPE_MACHINE_FURNACE));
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
