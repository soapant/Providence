#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define PURIFY_RECIPE_ID "purifier"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void PurifierInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Purifier",
      .overlayTex = "assets/block/machines/purifier_overlay.png",
      .recipeId = PURIFY_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Purifying Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, PurifierInit);
