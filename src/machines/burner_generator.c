#include "block.h"
#include "recipes.h"
#include "gui.h"
#include "game.h"
#include "items.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BURN_FUEL_SLOT 0
#define BURN_SLOT_COUNT 1
#define BURN_FUEL_TAG "fuel"
#define BURN_BUFFER_CAP 2000u
#define BURN_GEN_EU_PER_TICK 2u
#define BURN_BURN_TICKS 200u

typedef struct BurnerGenState {
  uint16_t burnLeft;
  uint16_t burnTotal;
} BurnerGenState;


static void BurnerEdit(MachineContext *ctx, void *ud) {
  (void)ud;
  ItemStack *fuel = MachineCtx_Slot(ctx, BURN_FUEL_SLOT);
  if (!fuel || !ctx->state) return;
  if (ctx->state->energyCount <= 0) return;
  BlockEnergyStorage *e = &ctx->state->energy[0];
  if (e->capacity == 0) return;

  int burnLeft = MachineCtx_GetProgress(ctx);
  if (burnLeft > 0) {
    uint32_t space = e->capacity > e->amount ? e->capacity - e->amount : 0;
    uint32_t gen = BURN_GEN_EU_PER_TICK;
    if (gen > space) gen = space;
    if (gen > 0) e->amount += gen;
    burnLeft--;
    MachineCtx_SetProgress(ctx, burnLeft);
    return;
  }

  if (e->amount >= e->capacity) return;
  if (!ItemStack_IsEmpty(fuel) && Item_HasTag(fuel->id, BURN_FUEL_TAG)) {
    if (--fuel->count == 0) ItemStack_Clear(fuel);
    MachineCtx_SetProgress(ctx, (int)BURN_BURN_TICKS);
  }
}

static void BurnerGenTickFn(struct World *w, int x, int y, int z, BlockId id, uint64_t tickTime, const MachineDef *m) {
  (void)id; (void)tickTime;
  Machine_Edit(w, x, y, z, m, BurnerEdit, NULL);
}

static void BurnerBuildGuiSlots(GuiScreen *scr, GuiLayout *l, struct GameState *game, const MachineDef *m, ItemStack *previewSlots, bool bound) {
  (void)game;
  int fx = l->contentX + 250;
  int fy = l->contentY;
  Gui_AddMachineSlot(scr, (Rectangle){(float)fx, (float)(fy + 2 * (l->slotSize + l->pad)), (float)l->slotSize, (float)l->slotSize}, m, BURN_FUEL_SLOT, previewSlots, bound);
}

static bool BurnerInteract(struct World *w, int x, int y, int z, struct GameState *game) {
  return Gui_OpenMachine(game, w, x, y, z, Machine_Find("burner_generator"));
}

REGISTER_MACHINE(burner_generator, "Burner Generator",
                 (.id = "burner_generator", .name = "Burner Generator", .inputSlots = 0,
                  .outputSlots = 0, .slotCount = 1, .kind = MACHINE_KIND_EU_PRODUCER,
                  .voltageTier = VOLT_ULV,
                  .slots = {
                    [BURN_FUEL_SLOT] = {.role = MACHINE_SLOT_AUX, .acceptTag = BURN_FUEL_TAG},
                  },
                  .energyStorageCount = 1,
                  .energyStorages = {{.capacity = BURN_BUFFER_CAP, .maxReceive = 0, .maxExtract = 8, .input = false, .output = true, .sides = BLOCK_SIDE_ALL}},
                  .buildGuiSlots = BurnerBuildGuiSlots, .tickFn = BurnerGenTickFn),
                 (.name = "Burner Generator",
                  .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                                       "assets/block/furnace_side.png",
                                       "assets/block/furnace_front.png"),
                  .solid = true, .drop = "Burner Generator", .tickInterval = 1,
                  .tickOnPlace = true, .onInteract = BurnerInteract));
