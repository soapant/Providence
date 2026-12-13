#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define MACERATOR_IN_SLOT 0
#define MACERATOR_OUT_SLOT 1
#define MACERATOR_OUTPUT_COUNT 6
#define MACERATOR_TANK_IN 0
#define MACERATOR_TANK_OUT 1
#define ORE_MILL_RECIPE_ID "ore_mill"
#define MACERATOR_TANK_CAPACITY 4000u

static MachineSlot slots[1 + MACERATOR_OUTPUT_COUNT] = {
      [MACERATOR_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [MACERATOR_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [MACERATOR_OUT_SLOT + 5] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void OreMillInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Ore Mill",
      .overlayTex = "assets/block/machines/macerator_overlay.png",
      .recipeId = ORE_MILL_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .slotCount = 1 + MACERATOR_OUTPUT_COUNT,
      .inputSlots = 1,
      .outputSlots = MACERATOR_OUTPUT_COUNT,
      .fluidTankCount = 2,
      .fluidTanks = {
          [0] = {.capacity = MACERATOR_TANK_CAPACITY, .input = true},
          [1] = {.capacity = MACERATOR_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 400,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, OreMillInit);
