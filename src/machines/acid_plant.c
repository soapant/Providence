#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ACID_RECIPE_ID "acid_plant"

static MachineSlot slots[] = {
    MACHINE_SLOT_OUT,
    {.role = MACHINE_SLOT_NONCONSUMABLE},
    MACHINE_SLOT_END,
};

static void AcidPlantInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Acid Plant",
      .overlayTex = "assets/block/machines/acid_plant_overlay.png",
      .recipeId = ACID_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Acidic Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, AcidPlantInit);
