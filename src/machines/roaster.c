#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ROAST_IN_SLOT 0
#define ROAST_OUT_A_SLOT 1
#define ROAST_OUT_B_SLOT 2
#define ROAST_GAS_IN 0
#define ROAST_GAS_OUT_A 1
#define ROAST_GAS_OUT_B 2
#define ROAST_RECIPE_ID "roaster"
#define ROAST_TANK_CAPACITY 4000u

static MachineSlot slots[3] = {
      [ROAST_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [ROAST_OUT_A_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [ROAST_OUT_B_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void RoasterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Roaster",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = ROAST_RECIPE_ID,
      .minTier = VOLT_HV,
      .slots = slots,
      .slotCount = 3,
      .inputSlots = 1,
      .outputSlots = 2,
      .fluidTankCount = 3,
      .fluidTanks = {
          [0] = {.capacity = ROAST_TANK_CAPACITY, .input = true},
          [1] = {.capacity = ROAST_TANK_CAPACITY, .output = true},
          [2] = {.capacity = ROAST_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 60,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, RoasterInit);
