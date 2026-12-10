#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define SMELT_IN_SLOT 0
#define SMELT_OUT_SLOT 1
#define SMELT_TANK_OUT 0
#define SMELT_RECIPE_ID "smelter"
#define SMELT_TANK_CAPACITY 4000u

static void SmelterTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void SmelterInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [SMELT_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [SMELT_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_UV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Smelter";
  def.overlayTex = "assets/block/machines/alloy_smelter_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 1;
  def.machine.fluidTanks[SMELT_TANK_OUT].capacity = SMELT_TANK_CAPACITY;
  def.machine.fluidTanks[SMELT_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = SMELT_RECIPE_ID;
  def.machine.tickFn = SmelterTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, SmelterInit);
