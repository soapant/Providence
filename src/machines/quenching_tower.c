#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define QUENCH_RECIPE_ID "quenching_tower"

static MachineSlot slots[] = {
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void QuenchingTowerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Quenching Tower",
      .overlayTex = "assets/block/machines/quenching_tower_overlay.png",
      .recipeId = QUENCH_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.output = true},
              {.output = true},
              {.output = true},
          },
      .defaultTime = 150,
      .multiblockCasing = "Quenching Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, QuenchingTowerInit);
