#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define SMELT_IN_A_SLOT 0
#define SMELT_IN_B_SLOT 1
#define SMELT_OUT_A_SLOT 2
#define SMELT_OUT_B_SLOT 3
#define SMELT_TANK_OUT_A 0
#define SMELT_TANK_OUT_B 1
#define SMELT_RECIPE_ID "smelter"
#define SMELT_TANK_CAPACITY 4000u

static MachineSlot slots[4] = {
      [SMELT_IN_A_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [SMELT_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [SMELT_OUT_A_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [SMELT_OUT_B_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void SmelterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Smelter",
      .overlayTex = "assets/block/machines/alloy_smelter_overlay.png",
      .recipeId = SMELT_RECIPE_ID,
      .minTier = VOLT_UV,
      .slots = slots,
      .slotCount = 4,
      .inputSlots = 2,
      .outputSlots = 2,
      .fluidTankCount = 2,
      .fluidTanks = {
          [0] = {.capacity = SMELT_TANK_CAPACITY, .output = true},
          [1] = {.capacity = SMELT_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 240,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, SmelterInit);
