#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define NEUTRAL_RECIPE_ID "neutralizer"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void NeutralizerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Neutralizer",
      .overlayTex = "assets/block/machines/neutralizer_overlay.png",
      .recipeId = NEUTRAL_RECIPE_ID,
      .minTier = VOLT_EV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 150,
      .multiblockCasing = "Neutralizing Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, NeutralizerInit);
