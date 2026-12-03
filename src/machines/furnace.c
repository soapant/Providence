#include "block.h"
#include "recipes.h"
#include "world.h"
#include "gui.h"
#include "game.h"
#include "items.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define FURNACE_INPUT_SLOT 0
#define FURNACE_FUEL_SLOT 1
#define FURNACE_OUTPUT_SLOT 2
#define FURNACE_FUEL_TAG "fuel"
#define FURNACE_TIME 40

typedef struct {
  const MachineDef *m;
} FurnaceCtx;

static void FurnaceTickEdit(BlockState *st, void *ud) {
  FurnaceCtx *ctx = (FurnaceCtx *)ud;
  const MachineDef *m = ctx->m;
  if (st == NULL || m == NULL)
    return;
  BlockState_EnsureSlots(st, m->slotCount);
  ItemStack *in = BlockState_Slot(st, FURNACE_INPUT_SLOT);
  ItemStack *fuel = BlockState_Slot(st, FURNACE_FUEL_SLOT);
  ItemStack *out = BlockState_Slot(st, FURNACE_OUTPUT_SLOT);
  if (in == NULL || fuel == NULL || out == NULL)
    return;

  const Recipe *r = Recipes_MatchSlots(RECIPE_MACHINE_FURNACE, in, 1);
  bool fuelOk =
      !ItemStack_IsEmpty(fuel) && Item_HasTag(fuel->id, FURNACE_FUEL_TAG);
  const ItemStack *res = Recipe_Output(r);
  bool canOutput = r != NULL && ItemStack_CanMerge(out, res->id, res->count);

  if (r != NULL && fuelOk && canOutput) {
    unsigned int time = r->time > 0 ? r->time : FURNACE_TIME;
    st->progress++;
    if ((unsigned int)st->progress >= time) {
      st->progress = 0;
      Recipes_ConsumeSlots(r, in, 1);
      if (--fuel->count == 0)
        ItemStack_Clear(fuel);
      ItemStack_Merge(out, res->id, res->count);
    }
  } else if (st->progress != 0) {
    st->progress = 0;
  }
}

static void FurnaceTick(struct World *w, int x, int y, int z, BlockId id,
                        uint64_t tickTime) {
  (void)id;
  (void)tickTime;
  const MachineDef *m = Machine_Find(RECIPE_MACHINE_FURNACE);
  if (m == NULL)
    return;
  FurnaceCtx ctx = {m};
  World_BlockStateEdit(w, x, y, z, FurnaceTickEdit, &ctx);
}

static void FurnaceBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, struct World *w, int x, int y, int z, ItemStack *previewSlots, bool bound) {
  (void)game; (void)m;
  int fx = l->contentX + 250;
  int fy = l->contentY;
  if (bound) {
    Gui_AddMachineSlotBound(scr, (Rectangle){(float)fx, (float)(fy + l->slotSize + l->pad), (float)l->slotSize, (float)l->slotSize}, w, x, y, z, m, FURNACE_INPUT_SLOT);
    Gui_AddMachineSlotBound(scr, (Rectangle){(float)fx, (float)(fy + 2 * (l->slotSize + l->pad)), (float)l->slotSize, (float)l->slotSize}, w, x, y, z, m, FURNACE_FUEL_SLOT);
    Gui_AddMachineSlotBound(scr, (Rectangle){(float)(fx + l->slotSize + l->pad + 20), (float)(fy + l->slotSize + l->pad + 30), (float)l->slotSize, (float)l->slotSize}, w, x, y, z, m, FURNACE_OUTPUT_SLOT);
  } else {
    Gui_AddSlotEx(scr, (Rectangle){(float)fx, (float)(fy + l->slotSize + l->pad), (float)l->slotSize, (float)l->slotSize}, &previewSlots[FURNACE_INPUT_SLOT], GUI_SLOT_FLAG_TAKE_ONLY|GUI_SLOT_FLAG_NO_QUICK, 0, NULL);
    Gui_AddSlotEx(scr, (Rectangle){(float)fx, (float)(fy + 2 * (l->slotSize + l->pad)), (float)l->slotSize, (float)l->slotSize}, &previewSlots[FURNACE_FUEL_SLOT], GUI_SLOT_FLAG_TAKE_ONLY|GUI_SLOT_FLAG_NO_QUICK, 0, FURNACE_FUEL_TAG);
    Gui_AddSlotEx(scr, (Rectangle){(float)(fx + l->slotSize + l->pad + 20), (float)(fy + l->slotSize + l->pad + 30), (float)l->slotSize, (float)l->slotSize}, &previewSlots[FURNACE_OUTPUT_SLOT], GUI_SLOT_FLAG_TAKE_ONLY|GUI_SLOT_FLAG_OUTPUT|GUI_SLOT_FLAG_NO_QUICK, 0, NULL);
  }
}

static bool FurnaceInteract(struct World *w, int x, int y, int z,
                            struct GameState *game) {
  const MachineDef *m = Machine_Find(RECIPE_MACHINE_FURNACE);
  if (m == NULL || !World_BlockStateEnsureSlots(w, x, y, z, m->slotCount))
    return false;
  GuiLayout l = Gui_MakeLayout(game->w, game->h);
  GuiScreen_Clear(&game->gui);
  GuiScreen_Init(&game->gui, l.panelX, l.panelY, l.panelW, l.panelH, m->name);
  game->gui.showItemList = true;
  FurnaceBuildGuiSlots(&game->gui, &l, game, m, w, x, y, z, NULL, true);
  Gui_AppendInventory(&game->gui, game->mainInv, 36, l.mainX, l.mainY, l.slotSize, l.pad);
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = x; game->guiBlockY = y; game->guiBlockZ = z;
  return true;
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
                  .buildGuiSlots = FurnaceBuildGuiSlots),
                 (.name = "Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Furnace", .tickInterval = 1,
                  .tick = FurnaceTick, .tickOnPlace = true,
                  .onInteract = FurnaceInteract));
