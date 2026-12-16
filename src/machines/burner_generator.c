#include "block.h"
#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "items.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BURN_FUEL_SLOT 0
#define BURN_FUEL_TAG "fuel"
#define BURN_GEN_EU_PER_TICK 2u
#define BURN_BURN_TICKS 200u

static void BurnerGenTick(MachineContext *ctx) {
  ItemStack *fuel = MachineCtx_Slot(ctx, BURN_FUEL_SLOT);
  if (!fuel || !ctx->state)
    return;
  if (ctx->state->energyCount <= 0)
    return;
  BlockEnergyStorage *e = &ctx->state->energy[0];
  if (e->capacity == 0)
    return;

  int burnLeft = MachineCtx_GetProgress(ctx);
  if (burnLeft > 0) {
    Machine_GenerateEu(ctx, 0, BURN_GEN_EU_PER_TICK);
    burnLeft--;
    MachineCtx_SetProgress(ctx, burnLeft);
    return;
  }

  if (e->amount >= e->capacity)
    return;
  if (!ItemStack_IsEmpty(fuel) && Item_HasTag(fuel->id, BURN_FUEL_TAG)) {
    uint32_t fv = Item_Get(fuel->id)->fuelValue;
    if (--fuel->count == 0)
      ItemStack_Clear(fuel);
    MachineCtx_SetProgress(ctx, (int)(fv > 0 ? fv : BURN_BURN_TICKS));
  }
}

static void BurnerGeneratorInit(void) {
  static MachineSlot slots[] = {
      {.role = MACHINE_SLOT_AUX, .acceptTag = BURN_FUEL_TAG},
      MACHINE_SLOT_END,
  };
  MachineDef m = {
      .id = "burner_generator",
      .name = "Burner Generator",
      .slots = slots,
      .kind = MACHINE_KIND_EU_PRODUCER,
      .voltageTier = VOLT_ULV,
      .energyStorageCount = 1,
      .energyStorages = {{.output = true}},
      .tickFn = BurnerGenTick,
  };

  BlockDef b = {
      .name = "Burner Generator",
      .tex = BLOCK_TEX_TBF("assets/block/furnace_top.png",
                           "assets/block/furnace_side.png",
                           "assets/block/furnace_front.png"),
      .solid = true,
      .drop = "Burner Generator",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BurnerGeneratorInit);
