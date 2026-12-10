#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ACID_OUT_SLOT 0
#define ACID_TANK_SO2 0
#define ACID_TANK_O2 1
#define ACID_TANK_WATER 2
#define ACID_TANK_OUT 3
#define ACID_RECIPE_ID "acid_plant"
#define ACID_TANK_CAPACITY 4000u

static void AcidPlantTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void AcidPlantInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[1] = {
      [ACID_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Acid Plant";
  def.overlayTex = "assets/block/machines/chemical_reactor_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 0;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 1;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 4;
  def.machine.fluidTanks[ACID_TANK_SO2].capacity = ACID_TANK_CAPACITY;
  def.machine.fluidTanks[ACID_TANK_SO2].input = true;
  def.machine.fluidTanks[ACID_TANK_O2].capacity = ACID_TANK_CAPACITY;
  def.machine.fluidTanks[ACID_TANK_O2].input = true;
  def.machine.fluidTanks[ACID_TANK_WATER].capacity = ACID_TANK_CAPACITY;
  def.machine.fluidTanks[ACID_TANK_WATER].input = true;
  def.machine.fluidTanks[ACID_TANK_OUT].capacity = ACID_TANK_CAPACITY;
  def.machine.fluidTanks[ACID_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = ACID_RECIPE_ID;
  def.machine.tickFn = AcidPlantTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, AcidPlantInit);
