#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define TAR_RECIPE_ID "tar_processing_unit"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void TarProcessingUnitInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Tar Processing Unit",
      .overlayTex = "assets/block/machines/tar_processing_unit_overlay.png",
      .recipeId = TAR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.output = true},
              {.output = true},
              {.output = true},
              {.output = true},
          },
      .defaultTime = 300,
      .multiblockCasing = "Chemical Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, TarProcessingUnitInit);
