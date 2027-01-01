#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FLUID_EXTRACTOR_RECIPE_ID "fluid_extractor"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    {.role = MACHINE_SLOT_NONCONSUMABLE},
    MACHINE_SLOT_END,
};

static void FluidExtractorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Fluid Extractor",
      .overlayTex = "assets/block/machines/fluid_extractor_overlay.png",
      .recipeId = FLUID_EXTRACTOR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.output = true},
          },
      .defaultTime = 100,
      .multiblockCasing = "Extracting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidExtractorInit);
