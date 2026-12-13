#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define QUENCH_OUT_SLOT 0
#define QUENCH_TANK_IN_A 0
#define QUENCH_TANK_IN_B 1
#define QUENCH_TANK_OUT_A 2
#define QUENCH_TANK_OUT_B 3
#define QUENCH_TANK_OUT_C 4
#define QUENCH_RECIPE_ID "quenching_tower"
#define QUENCH_TANK_CAPACITY 4000u

static MachineSlot slots[1] = {
      [QUENCH_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void QuenchingTowerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Quenching Tower",
      .overlayTex = "assets/block/machines/mixer_overlay.png",
      .recipeId = QUENCH_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .slotCount = 1,
      .inputSlots = 0,
      .outputSlots = 1,
      .fluidTankCount = 5,
      .fluidTanks = {
          [0] = {.capacity = QUENCH_TANK_CAPACITY, .input = true},
          [1] = {.capacity = QUENCH_TANK_CAPACITY, .input = true},
          [2] = {.capacity = QUENCH_TANK_CAPACITY, .output = true},
          [3] = {.capacity = QUENCH_TANK_CAPACITY, .output = true},
          [4] = {.capacity = QUENCH_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 150,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, QuenchingTowerInit);
