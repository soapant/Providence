#include "block.h"
#include "recipes.h"
#include "gui.h"
#include "game.h"
#include "items.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EF_IN_SLOT 0
#define EF_OUT_SLOT 1
#define EF_SLOT_COUNT 2


static void ElectricFurnaceEdit(MachineContext *ctx, void *ud) {
  (void)ud;
  ItemStack *in = MachineCtx_Slot(ctx, EF_IN_SLOT);
  ItemStack *out = MachineCtx_Slot(ctx, EF_OUT_SLOT);
  if (!in || !out) return;
  Machine_TickEuRecipe(ctx, in, 1, out, 100);
}

static void ElectricFurnaceTick(struct World *w, int x, int y, int z, BlockId id, uint64_t tickTime, const MachineDef *m) {
  (void)id; (void)tickTime;
  Machine_Edit(w, x, y, z, m, ElectricFurnaceEdit, NULL);
}

static void ElectricFurnaceBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, ItemStack *previewSlots, bool bound) {
  (void)game;
  int fx = l->contentX + 250;
  int fy = l->contentY;
  Gui_AddMachineSlot(scr, (Rectangle){(float)fx, (float)(fy + l->slotSize + l->pad), (float)l->slotSize, (float)l->slotSize}, m, EF_IN_SLOT, previewSlots, bound);
  Gui_AddMachineSlot(scr, (Rectangle){(float)(fx + l->slotSize + l->pad + 20), (float)(fy + l->slotSize + l->pad + 30), (float)l->slotSize, (float)l->slotSize}, m, EF_OUT_SLOT, previewSlots, bound);
}

static bool ElectricFurnaceInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  return Gui_OpenMachine(game, w, x, y, z, Machine_Find("electric_furnace"));
}

REGISTER_MACHINE(electric_furnace, "Electric Furnace",
                 (.id = "electric_furnace", .name = "Electric Furnace", .inputSlots = 1,
                  .outputSlots = 1, .slotCount = 2, .kind = MACHINE_KIND_EU_CONSUMER,
                  .voltageTier = VOLT_ULV,
                  .slots = {
                    [EF_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
                    [EF_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
                  },
                  .energyStorageCount = 1,
                  .energyStorages = {{.capacity = 0, .maxReceive = 8, .maxExtract = 0, .input = true, .output = false, .sides = BLOCK_SIDE_ALL}},
                  .buildGuiSlots = ElectricFurnaceBuildGuiSlots, .tickFn = ElectricFurnaceTick),
                 (.name = "Electric Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Electric Furnace", .tickInterval = 1,
                  .tickOnPlace = true, .onInteract = ElectricFurnaceInteract));
