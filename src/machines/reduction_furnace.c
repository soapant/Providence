#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define REDUCTION_RECIPE_ID "reduction_furnace"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void ReductionFurnaceInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Reduction Furnace",
      .overlayTex = "assets/block/machines/reduction_furnace_overlay.png",
      .recipeId = REDUCTION_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .fluidTanks =
          {
              {.output = true},
          },
      .defaultTime = 400,
      .multiblockCasing = "Smelting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ReductionFurnaceInit);
