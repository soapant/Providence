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
#define EF_BUFFER_CAP 2048u

static void ElectricFurnaceEdit(MachineContext *ctx, void *ud) {
  (void)ud;
  ItemStack *in = MachineCtx_Slot(ctx, EF_IN_SLOT);
  ItemStack *out = MachineCtx_Slot(ctx, EF_OUT_SLOT);
  if (!in || !out) return;

  const Recipe *r = Recipes_MatchSlots("electric_furnace", in, 1);
  if (!r || r->energyType != RECIPE_ENERGY_EU) {
    if (MachineCtx_GetProgress(ctx) != 0) MachineCtx_SetProgress(ctx, 0);
    return;
  }
  if (r->minTier > ctx->def->voltageTier) {
    if (MachineCtx_GetProgress(ctx) != 0) MachineCtx_SetProgress(ctx, 0);
    return;
  }
  const ItemStack *res = Recipe_Output(r);
  if (!res || res->count == 0 || !ItemStack_CanMerge(out, res->id, res->count)) {
    return;
  }

  if (!ctx->state || ctx->state->energyCount <= 0) return;
  BlockEnergyStorage *e = &ctx->state->energy[0];

  int steps = VoltageTier_OverclockSteps((VoltageTier)ctx->def->voltageTier, (VoltageTier)r->minTier);
  uint64_t euPerTick64 = VoltageTier_OcEuPerTick((VoltageTier)r->minTier, steps);
  uint32_t baseTime = r->time > 0 ? r->time : 100u;
  uint32_t fullTime = VoltageTier_OcMinTicks(baseTime, steps);
  if (euPerTick64 == 0) euPerTick64 = r->euPerTick;
  if (euPerTick64 > UINT32_MAX) euPerTick64 = UINT32_MAX;
  uint32_t euPerTick = (uint32_t)euPerTick64;

  if (e->amount < euPerTick) return;
  e->amount -= euPerTick;
  int prog = MachineCtx_GetProgress(ctx) + 1;
  if ((uint32_t)prog >= fullTime) {
    MachineCtx_SetProgress(ctx, 0);
    Recipes_ConsumeSlots(r, in, 1);
    ItemStack_Merge(out, res->id, res->count);
  } else {
    MachineCtx_SetProgress(ctx, prog);
  }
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
                  .energyStorages = {{.capacity = EF_BUFFER_CAP, .maxReceive = 8, .maxExtract = 0, .input = true, .output = false, .sides = BLOCK_SIDE_ALL}},
                  .buildGuiSlots = ElectricFurnaceBuildGuiSlots, .tickFn = ElectricFurnaceTick),
                 (.name = "Electric Furnace",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Electric Furnace", .tickInterval = 1,
                  .tickOnPlace = true, .onInteract = ElectricFurnaceInteract));
