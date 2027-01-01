#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define MIXER_RECIPE_ID "mixer"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void MixerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Mixer",
      .overlayTex = "assets/block/machines/mixer_overlay.png",
      .recipeId = MIXER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.input = true},
              {.output = true},
          },
      .defaultTime = 100,
      .multiblockCasing = "Mixing Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MixerInit);
