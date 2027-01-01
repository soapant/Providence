#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COKE_RECIPE_ID "coke_oven"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void CokeOvenInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Coke Oven",
      .overlayTex = "assets/block/machines/coke_oven_overlay.png",
      .recipeId = COKE_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .fluidTanks =
          {
              {.output = true},
              {.output = true},
          },
      .defaultTime = 1200,
      .multiblockCasing = "Smelting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CokeOvenInit);
