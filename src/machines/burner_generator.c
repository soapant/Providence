#include "block.h"
#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "items.h"
#include "energy_tier.h"
#include "capability.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BURN_FUEL_SLOT 0
#define BURN_FUEL_TAG "fuel"
#define BURN_GEN_EU_PER_TICK 2u
#define BURN_BURN_TICKS 200u

static void BurnerGenTick(MachineContext *ctx) {
  ItemStack *fuel = MachineCtx_Slot(ctx, BURN_FUEL_SLOT);
  if (!fuel || !ctx->state || !ctx->world)
    return;
  EnergyCapability energy = {0};
  if (!World_GetEnergyCapability(ctx->world, ctx->x, ctx->y, ctx->z, &energy))
    return;
  if (EnergyCap_StorageCount(&energy) <= 0)
    return;
  U128 stored = 0, capacity = 0;
  if (!EnergyCap_Get(&energy, 0, &stored, &capacity) || capacity == 0)
    return;

  int burnLeft = MachineCtx_GetProgress(ctx);
  if (burnLeft > 0) {
    Machine_GenerateEu(ctx, 0, BURN_GEN_EU_PER_TICK);
    burnLeft--;
    MachineCtx_SetProgress(ctx, burnLeft);
    return;
  }

  if (stored >= capacity)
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
      .overlayTex = "assets/block/machines/burner_generator_overlay.png",
      .casingBlock = "ULV Machine Casing",
      .solid = true,
      .drop = "Burner Generator",
      .onInteract = MachineInteractDefault,
  };
  Machine_RegisterBlock(&m, &b, NULL);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BurnerGeneratorInit);
