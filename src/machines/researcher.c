#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define RESEARCHER_RECIPE_ID "researcher"

static MachineSlot researcherSlots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_INPUT},
    [2] = {.role = MACHINE_SLOT_INPUT},
    [3] = {.role = MACHINE_SLOT_INPUT},
    [4] = {.role = MACHINE_SLOT_INPUT},
    [5] = {.role = MACHINE_SLOT_INPUT},
    [6] = {.role = MACHINE_SLOT_INPUT},
    [7] = {.role = MACHINE_SLOT_INPUT},
    [8] = {.role = MACHINE_SLOT_INPUT},
    [9] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void ResearcherInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Researcher",
      .overlayTex = "assets/block/machines/assembler_overlay.png",
      .recipeId = RESEARCHER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = researcherSlots,
      .slotCount = 10,
      .inputSlots = 9,
      .outputSlots = 1,
      .fluidTankCount = 3,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.input = true},
              [2] = {.input = true},
          },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ResearcherInit);
