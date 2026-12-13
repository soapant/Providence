#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ELECTRO_IN_A_SLOT 0
#define ELECTRO_IN_B_SLOT 1
#define ELECTRO_OUT_SLOT 2
#define ELECTRO_TANK_IN 0
#define ELECTRO_TANK_OUT_A 1
#define ELECTRO_TANK_OUT_B 2
#define ELECTRO_TANK_OUT_C 3
#define ELECTRO_RECIPE_ID "electrolyzer"
#define ELECTRO_TANK_CAPACITY 4000u

static MachineSlot slots[3] = {
      [ELECTRO_IN_A_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [ELECTRO_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [ELECTRO_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void ElectrolyzerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Electrolyzer",
      .overlayTex = "assets/block/machines/electrolyzer_overlay.png",
      .recipeId = ELECTRO_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .slotCount = 3,
      .inputSlots = 2,
      .outputSlots = 1,
      .fluidTankCount = 4,
      .fluidTanks = {
          [0] = {.capacity = ELECTRO_TANK_CAPACITY, .input = true},
          [1] = {.capacity = ELECTRO_TANK_CAPACITY, .output = true},
          [2] = {.capacity = ELECTRO_TANK_CAPACITY, .output = true},
          [3] = {.capacity = ELECTRO_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 400,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ElectrolyzerInit);
