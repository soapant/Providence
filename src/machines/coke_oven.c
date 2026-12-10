#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COKE_IN_SLOT 0
#define COKE_OUT_SLOT 1
#define COKE_GAS_TANK 0
#define COKE_RECIPE_ID "coke_oven"
#define COKE_TANK_CAPACITY 4000u

static void CokeOvenTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 200);
}

static void CokeOvenInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [COKE_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [COKE_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Coke Oven";
  def.overlayTex = "assets/block/machines/furnace_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 1;
  def.machine.fluidTanks[COKE_GAS_TANK].capacity = COKE_TANK_CAPACITY;
  def.machine.fluidTanks[COKE_GAS_TANK].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = COKE_RECIPE_ID;
  def.machine.tickFn = CokeOvenTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CokeOvenInit);
