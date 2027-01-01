#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define SMELT_RECIPE_ID "smelter"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void SmelterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Smelter",
      .overlayTex = "assets/block/machines/smelter_overlay.png",
      .recipeId = SMELT_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .fluidTanks =
          {
              {.output = true},
              {.output = true},
          },
      .defaultTime = 240,
      .multiblockCasing = "Smelting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, SmelterInit);
