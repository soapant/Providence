#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FLUID_EXTRACTOR_IN_SLOT 0
#define FLUID_EXTRACTOR_RECIPE_ID "fluid_extractor"
#define FLUID_EXTRACTOR_TANK_CAPACITY 4000u

static void FluidExtractorTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void FluidExtractorInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[] = {
      [FLUID_EXTRACTOR_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
  };
  VoltageTier tiers[VOLT_COUNT];
  for (int t = 0; t < VOLT_COUNT; t++)
    tiers[t] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Fluid Extractor";
  def.tiers = tiers;
  def.overlayTex = "assets/block/machines/fluid_heater_overlay.png";
  def.tierCount = VOLT_COUNT;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.slotCount = 1;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 1;
  def.machine.fluidTanks[0].capacity = FLUID_EXTRACTOR_TANK_CAPACITY;
  def.machine.fluidTanks[0].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = FLUID_EXTRACTOR_RECIPE_ID;
  def.machine.tickFn = FluidExtractorTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidExtractorInit);
