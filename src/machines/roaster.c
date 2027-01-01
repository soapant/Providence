#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ROAST_RECIPE_ID "roaster"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN, MACHINE_SLOT_OUT, MACHINE_SLOT_OUT,
    MACHINE_SLOT_IN, MACHINE_SLOT_END,
};

static void RoasterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Roaster",
      .overlayTex = "assets/block/machines/roaster_overlay.png",
      .recipeId = ROAST_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
              {.output = true},
              {.input = true},
              {.output = true},
          },
      .defaultTime = 120,
      .multiblockCasing = "Roasting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, RoasterInit);
