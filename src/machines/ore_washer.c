#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ORE_WASHER_IN_SLOT 0
#define ORE_WASHER_OUT_SLOT 1
#define ORE_WASHER_TAILINGS_SLOT 2
#define ORE_WASHER_TANK_IN 0
#define ORE_WASHER_TANK_OUT 1
#define ORE_WASHER_RECIPE_ID "ore_washer"
#define ORE_WASHER_TANK_CAPACITY 4000u

static void OreWasherTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void OreWasherInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[3] = {
      [ORE_WASHER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [ORE_WASHER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [ORE_WASHER_TAILINGS_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Ore Washer";
  def.overlayTex = "assets/block/machines/ore_washer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 2;
  def.machine.slotCount = 3;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 2;
  def.machine.fluidTanks[ORE_WASHER_TANK_IN].capacity = ORE_WASHER_TANK_CAPACITY;
  def.machine.fluidTanks[ORE_WASHER_TANK_IN].input = true;
  def.machine.fluidTanks[ORE_WASHER_TANK_OUT].capacity = ORE_WASHER_TANK_CAPACITY;
  def.machine.fluidTanks[ORE_WASHER_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = ORE_WASHER_RECIPE_ID;
  def.machine.tickFn = OreWasherTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, OreWasherInit);
