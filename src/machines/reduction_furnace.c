#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define REDUCTION_IN_SLOT 0
#define REDUCTION_REDUCTANT_SLOT 1
#define REDUCTION_OUT_SLOT 2
#define REDUCTION_SLAG_SLOT 3
#define REDUCTION_RECIPE_ID "reduction_furnace"

static void ReductionFurnaceTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 60);
}

static void ReductionFurnaceInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[4] = {
      [REDUCTION_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [REDUCTION_REDUCTANT_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [REDUCTION_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [REDUCTION_SLAG_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_EV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Reduction Furnace";
  def.overlayTex = "assets/block/machines/ore_washer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 2;
  def.machine.outputSlots = 2;
  def.machine.slotCount = 4;
  def.machine.slots = slots;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = REDUCTION_RECIPE_ID;
  def.machine.tickFn = ReductionFurnaceTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ReductionFurnaceInit);
