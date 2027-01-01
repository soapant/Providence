#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define RESEARCHER_RECIPE_ID "researcher"

static MachineSlot researcherSlots[] = {
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void ResearcherInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Researcher",
      .overlayTex = "assets/block/machines/researcher_overlay.png",
      .recipeId = RESEARCHER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = researcherSlots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.input = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Precision Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ResearcherInit);
