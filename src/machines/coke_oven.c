#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COKE_IN_SLOT 0
#define COKE_OUT_SLOT 1
#define COKE_GAS_TANK 0
#define COKE_GAS_TANK_B 1
#define COKE_RECIPE_ID "coke_oven"
#define COKE_TANK_CAPACITY 4000u

static MachineSlot slots[2] = {
      [COKE_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [COKE_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void CokeOvenInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Coke Oven",
      .overlayTex = "assets/block/machines/furnace_overlay.png",
      .recipeId = COKE_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 2,
      .fluidTanks = {
          [0] = {.capacity = COKE_TANK_CAPACITY, .output = true},
          [1] = {.capacity = COKE_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 1200,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CokeOvenInit);
