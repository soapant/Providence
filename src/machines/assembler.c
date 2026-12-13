#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ASSEMBLER_RECIPE_ID "assembler"
#define ASSEMBLER_TANK_CAPACITY 4000u

static MachineSlot assemblerSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_INPUT},
      [2] = {.role = MACHINE_SLOT_INPUT},
      [3] = {.role = MACHINE_SLOT_INPUT},
      [4] = {.role = MACHINE_SLOT_INPUT},
      [5] = {.role = MACHINE_SLOT_INPUT},
      [6] = {.role = MACHINE_SLOT_INPUT},
      [7] = {.role = MACHINE_SLOT_INPUT},
      [8] = {.role = MACHINE_SLOT_INPUT},
      [9] = {.role = MACHINE_SLOT_INPUT},
      [10] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void AssemblerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Assembler",
      .overlayTex = "assets/block/machines/assembler_overlay.png",
      .recipeId = ASSEMBLER_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = assemblerSlots,
      .slotCount = 11,
      .inputSlots = 10,
      .outputSlots = 1,
      .fluidTankCount = 3,
      .fluidTanks = {
          [0] = {.capacity = ASSEMBLER_TANK_CAPACITY, .input = true},
          [1] = {.capacity = ASSEMBLER_TANK_CAPACITY, .input = true},
          [2] = {.capacity = ASSEMBLER_TANK_CAPACITY, .input = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, AssemblerInit);
