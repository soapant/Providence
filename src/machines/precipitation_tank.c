#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define PRECIP_IN_SLOT 0
#define PRECIP_OUT_SLOT 1
#define PRECIP_TANK_IN 0
#define PRECIP_TANK_OUT 1
#define PRECIP_RECIPE_ID "precipitation_tank"
#define PRECIP_TANK_CAPACITY 8000u

static void PrecipitationTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 40);
}

static void PrecipitationInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [PRECIP_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [PRECIP_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_HV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Precipitation Tank";
  def.overlayTex = "assets/block/machines/ore_washer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 2;
  def.machine.fluidTanks[PRECIP_TANK_IN].capacity = PRECIP_TANK_CAPACITY;
  def.machine.fluidTanks[PRECIP_TANK_IN].input = true;
  def.machine.fluidTanks[PRECIP_TANK_OUT].capacity = PRECIP_TANK_CAPACITY;
  def.machine.fluidTanks[PRECIP_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = PRECIP_RECIPE_ID;
  def.machine.tickFn = PrecipitationTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, PrecipitationInit);
