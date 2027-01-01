#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ELECTRO_RECIPE_ID "electrolyzer"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void ElectrolyzerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Electrolyzer",
      .overlayTex = "assets/block/machines/electrolyzer_overlay.png",
      .recipeId = ELECTRO_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
              {.output = true},
              {.output = true},
          },
      .defaultTime = 400,
      .multiblockCasing = "Electrolyzer Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ElectrolyzerInit);
