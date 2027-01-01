#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define PRECIP_RECIPE_ID "precipitation_tank"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void PrecipitationTankInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Precipitation Tank",
      .overlayTex = "assets/block/machines/precipitation_tank_overlay.png",
      .recipeId = PRECIP_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.output = true},
          },
      .defaultTime = 400,
      .multiblockCasing = "Precipitation Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, PrecipitationTankInit);
