#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ELECTRO_OUT_SLOT 0
#define ELECTRO_TANK_WATER 0
#define ELECTRO_TANK_OXYGEN 1
#define ELECTRO_TANK_HYDROGEN 2
#define ELECTRO_RECIPE_ID "electrolyzer"
#define ELECTRO_TANK_CAPACITY 4000u

static void ElectrolyzerTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void ElectrolyzerInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[1] = {
      [ELECTRO_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_LV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Electrolyzer";
  def.overlayTex = "assets/block/machines/electrolyzer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 0;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 1;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 3;
  def.machine.fluidTanks[ELECTRO_TANK_WATER].capacity = ELECTRO_TANK_CAPACITY;
  def.machine.fluidTanks[ELECTRO_TANK_WATER].input = true;
  def.machine.fluidTanks[ELECTRO_TANK_OXYGEN].capacity = ELECTRO_TANK_CAPACITY;
  def.machine.fluidTanks[ELECTRO_TANK_OXYGEN].output = true;
  def.machine.fluidTanks[ELECTRO_TANK_HYDROGEN].capacity = ELECTRO_TANK_CAPACITY;
  def.machine.fluidTanks[ELECTRO_TANK_HYDROGEN].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = ELECTRO_RECIPE_ID;
  def.machine.tickFn = ElectrolyzerTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ElectrolyzerInit);
