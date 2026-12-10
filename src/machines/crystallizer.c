#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CRYSTAL_IN_SLOT 0
#define CRYSTAL_OUT_SLOT 1
#define CRYSTAL_TANK_IN 0
#define CRYSTAL_RECIPE_ID "crystallizer"
#define CRYSTAL_TANK_CAPACITY 4000u

static void CrystallizerTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 40);
}

static void CrystallizerInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [CRYSTAL_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CRYSTAL_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_EV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Crystallizer";
  def.overlayTex = "assets/block/machines/ore_washer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 1;
  def.machine.fluidTanks[CRYSTAL_TANK_IN].capacity = CRYSTAL_TANK_CAPACITY;
  def.machine.fluidTanks[CRYSTAL_TANK_IN].input = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = CRYSTAL_RECIPE_ID;
  def.machine.tickFn = CrystallizerTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystallizerInit);
