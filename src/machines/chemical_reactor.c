#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CHEM_IN_A_SLOT 0
#define CHEM_IN_B_SLOT 1
#define CHEM_OUT_A_SLOT 2
#define CHEM_OUT_B_SLOT 3
#define CHEM_TANK_IN_A 0
#define CHEM_TANK_IN_B 1
#define CHEM_TANK_IN_C 2
#define CHEM_TANK_OUT_A 3
#define CHEM_TANK_OUT_B 4
#define CHEM_RECIPE_ID "chemical_reactor"
#define CHEM_TANK_CAPACITY 4000u

static void ChemicalReactorTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 40);
}

static void ChemicalReactorInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[4] = {
      [CHEM_IN_A_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CHEM_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CHEM_OUT_A_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CHEM_OUT_B_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_LV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Chemical Reactor";
  def.overlayTex = "assets/block/machines/chemical_reactor_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 2;
  def.machine.outputSlots = 2;
  def.machine.slotCount = 4;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 5;
  for (int i = CHEM_TANK_IN_A; i <= CHEM_TANK_IN_C; i++) {
    def.machine.fluidTanks[i].capacity = CHEM_TANK_CAPACITY;
    def.machine.fluidTanks[i].input = true;
  }
  for (int i = CHEM_TANK_OUT_A; i <= CHEM_TANK_OUT_B; i++) {
    def.machine.fluidTanks[i].capacity = CHEM_TANK_CAPACITY;
    def.machine.fluidTanks[i].output = true;
  }
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = CHEM_RECIPE_ID;
  def.machine.tickFn = ChemicalReactorTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ChemicalReactorInit);
