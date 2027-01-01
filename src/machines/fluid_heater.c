#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FLUID_HEATER_RECIPE_ID "fluid_heater"

static MachineSlot slots[] = {
    MACHINE_SLOT_END,
};

static void FluidHeaterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Fluid Heater",
      .overlayTex = "assets/block/machines/fluid_heater_overlay.png",
      .recipeId = FLUID_HEATER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 100,
      .multiblockCasing = "Heated Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidHeaterInit);
