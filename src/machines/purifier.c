#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define PURIFY_IN_SLOT 0
#define PURIFY_OUT_SLOT 1
#define PURIFY_TANK_IN 0
#define PURIFY_TANK_OUT 1
#define PURIFY_TANK_CAPACITY 4000u
#define PURIFY_RECIPE_ID "purifier"

static void PurifierTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 40);
}

static void PurifierInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [PURIFY_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [PURIFY_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_EV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Purifier";
  def.overlayTex = "assets/block/machines/ore_washer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 2;
  def.machine.fluidTanks[PURIFY_TANK_IN].capacity = PURIFY_TANK_CAPACITY;
  def.machine.fluidTanks[PURIFY_TANK_IN].input = true;
  def.machine.fluidTanks[PURIFY_TANK_OUT].capacity = PURIFY_TANK_CAPACITY;
  def.machine.fluidTanks[PURIFY_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = PURIFY_RECIPE_ID;
  def.machine.tickFn = PurifierTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, PurifierInit);
