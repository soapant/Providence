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
#define CHEM_TANK_OUT_C 5
#define CHEM_RECIPE_ID "chemical_reactor"
#define CHEM_TANK_CAPACITY 4000u

static MachineSlot slots[4] = {
      [CHEM_IN_A_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CHEM_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CHEM_OUT_A_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CHEM_OUT_B_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void ChemicalReactorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Chemical Reactor",
      .overlayTex = "assets/block/machines/chemical_reactor_overlay.png",
      .recipeId = CHEM_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .slotCount = 4,
      .inputSlots = 2,
      .outputSlots = 2,
      .fluidTankCount = 6,
      .fluidTanks = {
          [0] = {.capacity = CHEM_TANK_CAPACITY, .input = true},
          [1] = {.capacity = CHEM_TANK_CAPACITY, .input = true},
          [2] = {.capacity = CHEM_TANK_CAPACITY, .input = true},
          [3] = {.capacity = CHEM_TANK_CAPACITY, .output = true},
          [4] = {.capacity = CHEM_TANK_CAPACITY, .output = true},
          [5] = {.capacity = CHEM_TANK_CAPACITY, .output = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ChemicalReactorInit);
