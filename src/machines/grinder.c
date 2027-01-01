#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define GRINDER_RECIPE_ID "grinder"

static MachineSlot grinderSlots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void GrinderInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Grinder",
      .overlayTex = "assets/block/machines/grinder_overlay.png",
      .recipeId = GRINDER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = grinderSlots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 120,
      .multiblockCasing = "Grinding Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, GrinderInit);
