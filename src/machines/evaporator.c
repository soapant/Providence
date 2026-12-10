#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define EVAP_OUT_SLOT 0
#define EVAP_TANK_IN 0
#define EVAP_TANK_OUT_A 1
#define EVAP_TANK_OUT_B 2
#define EVAP_RECIPE_ID "evaporator"
#define EVAP_TANK_CAPACITY 4000u

static void EvaporatorTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 40);
}

static void EvaporatorInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[1] = {
      [EVAP_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Evaporator";
  def.overlayTex = "assets/block/machines/fluid_heater_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 1;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 3;
  def.machine.fluidTanks[EVAP_TANK_IN].capacity = EVAP_TANK_CAPACITY;
  def.machine.fluidTanks[EVAP_TANK_IN].input = true;
  for (int i = EVAP_TANK_OUT_A; i <= EVAP_TANK_OUT_B; i++) {
    def.machine.fluidTanks[i].capacity = EVAP_TANK_CAPACITY;
    def.machine.fluidTanks[i].output = true;
  }
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = EVAP_RECIPE_ID;
  def.machine.tickFn = EvaporatorTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, EvaporatorInit);
