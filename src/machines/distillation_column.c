#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COLUMN_IN_A_SLOT 0
#define COLUMN_IN_B_SLOT 1
#define COLUMN_OUT_A_SLOT 2
#define COLUMN_OUT_B_SLOT 3
#define COLUMN_TANK_IN_A 0
#define COLUMN_TANK_IN_B 1
#define COLUMN_TANK_IN_C 2
#define COLUMN_TANK_OUT_A 3
#define COLUMN_TANK_OUT_B 4
#define COLUMN_TANK_OUT_C 5
#define COLUMN_TANK_OUT_D 6
#define COLUMN_RECIPE_ID "distillation_column"
#define COLUMN_TANK_CAPACITY 4000u

static MachineSlot slots[4] = {
      [COLUMN_IN_A_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [COLUMN_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [COLUMN_OUT_A_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [COLUMN_OUT_B_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void DistillationColumnInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Distillation Column",
      .overlayTex = "assets/block/machines/distillery_overlay.png",
      .recipeId = COLUMN_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .slotCount = 4,
      .inputSlots = 2,
      .outputSlots = 2,
      .fluidTankCount = 7,
      .fluidTanks = {
          [0] = {.capacity = COLUMN_TANK_CAPACITY, .input = true},
          [1] = {.capacity = COLUMN_TANK_CAPACITY, .input = true},
          [2] = {.capacity = COLUMN_TANK_CAPACITY, .input = true},
          [3] = {.capacity = COLUMN_TANK_CAPACITY, .output = true},
          [4] = {.capacity = COLUMN_TANK_CAPACITY, .output = true},
          [5] = {.capacity = COLUMN_TANK_CAPACITY, .output = true},
          [6] = {.capacity = COLUMN_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 100,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DistillationColumnInit);
