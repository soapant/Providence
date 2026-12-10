#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define MACERATOR_IN_SLOT 0
#define MACERATOR_OUT_SLOT 1
#define MACERATOR_OUTPUT_COUNT 6
#define MACERATOR_TANK_IN 0
#define MACERATOR_TANK_OUT 1
#define ORE_MILL_RECIPE_ID "ore_mill"
#define MACERATOR_TANK_CAPACITY 4000u

static void OreMillTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void OreMillInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[1 + MACERATOR_OUTPUT_COUNT] = {
      [MACERATOR_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [MACERATOR_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 5] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_LV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Ore Mill";
  def.overlayTex = "assets/block/machines/macerator_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = MACERATOR_OUTPUT_COUNT;
  def.machine.slotCount = 1 + MACERATOR_OUTPUT_COUNT;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 2;
  def.machine.fluidTanks[MACERATOR_TANK_IN].capacity = MACERATOR_TANK_CAPACITY;
  def.machine.fluidTanks[MACERATOR_TANK_IN].input = true;
  def.machine.fluidTanks[MACERATOR_TANK_OUT].capacity = MACERATOR_TANK_CAPACITY;
  def.machine.fluidTanks[MACERATOR_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = ORE_MILL_RECIPE_ID;
  def.machine.tickFn = OreMillTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, OreMillInit);
