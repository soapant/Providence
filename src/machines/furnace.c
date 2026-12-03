#include "block.h"
#include "recipes.h"
#include "world.h"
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

static bool FurnaceInteract(struct World *w, int x, int y, int z,
                            struct GameState *game) {
  const MachineDef *m = Machine_Find(RECIPE_MACHINE_FURNACE);
  if (m == NULL || !World_BlockStateEnsureSlots(w, x, y, z, m->slotCount))
    return false;

  const int slotSize = 64, pad = 4;
  int panelW = 9 * (slotSize + pad) + pad + pad * 2;
  int panelH = 4 * (slotSize + pad) + 3 * (slotSize + pad) + pad * 2 + 60;
  int panelX = (game->w - panelW) / 2;
  int panelY = (game->h - panelH) / 2;
  GuiScreen_Clear(&game->gui);
  GuiScreen_Init(&game->gui, panelX, panelY, panelW, panelH, m->name);
  game->guiOpen = true;
  game->invOpen = true;
  game->guiBlockX = x;
  game->guiBlockY = y;
  game->guiBlockZ = z;
  GuiScreen *scr = &game->gui;
  scr->showItemList = true;

  int fx = scr->panelX + pad + 250;
  int fy = scr->panelY + pad - 50;
  Gui_AddMachineSlotBound(scr,
                          (Rectangle){(float)fx, (float)(fy + slotSize + pad),
                                      (float)slotSize, (float)slotSize},
                          w, x, y, z, m, FURNACE_INPUT_SLOT);
  Gui_AddMachineSlotBound(scr,
                          (Rectangle){(float)fx,
                                      (float)(fy + 2 * (slotSize + pad)),
                                      (float)slotSize, (float)slotSize},
                          w, x, y, z, m, FURNACE_FUEL_SLOT);
  Gui_AddMachineSlotBound(scr,
                          (Rectangle){(float)(fx + slotSize + pad + 20),
                                      (float)(fy + slotSize + pad + 30),
                                      (float)slotSize, (float)slotSize},
                          w, x, y, z, m, FURNACE_OUTPUT_SLOT);

  int mainX = scr->panelX + pad;
  int mainY = fy + 3 * (slotSize + pad) + 32;
  Gui_AppendInventory(scr, game->mainInv, 36, mainX, mainY, slotSize, pad);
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
                      }),
                 (.name = "Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Furnace", .tickInterval = 1,
                  .tick = FurnaceTick, .tickOnPlace = true,
                  .onInteract = FurnaceInteract));
