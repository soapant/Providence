#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CAST_MOLD_SLOT 0
#define CAST_OUT_SLOT 1
#define CAST_TANK_IN 0
#define CAST_RECIPE_ID "casting_machine"
#define CAST_TANK_CAPACITY 4000u

static void CastingMachineTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void CastingMachineInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [CAST_MOLD_SLOT] = {.role = MACHINE_SLOT_NONCONSUMABLE},
      [CAST_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_UV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Casting Machine";
  def.overlayTex = "assets/block/machines/fluid_solidifier_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 0;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 1;
  def.machine.fluidTanks[CAST_TANK_IN].capacity = CAST_TANK_CAPACITY;
  def.machine.fluidTanks[CAST_TANK_IN].input = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = CAST_RECIPE_ID;
  def.machine.tickFn = CastingMachineTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CastingMachineInit);
