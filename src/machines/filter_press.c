#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FILTER_OUT_SLOT 0
#define FILTER_TANK_IN 0
#define FILTER_TANK_OUT 1
#define FILTER_RECIPE_ID "filter_press"
#define FILTER_TANK_CAPACITY 4000u

static void FilterPressTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void FilterPressInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[1] = {
      [FILTER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_LV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Filter Press";
  def.overlayTex = "assets/block/machines/sifter_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 0;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 1;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 2;
  def.machine.fluidTanks[FILTER_TANK_IN].capacity = FILTER_TANK_CAPACITY;
  def.machine.fluidTanks[FILTER_TANK_IN].input = true;
  def.machine.fluidTanks[FILTER_TANK_OUT].capacity = FILTER_TANK_CAPACITY;
  def.machine.fluidTanks[FILTER_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = FILTER_RECIPE_ID;
  def.machine.tickFn = FilterPressTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FilterPressInit);
