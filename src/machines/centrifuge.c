#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CENT_RECIPE_ID "centrifuge"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void CentrifugeInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Centrifuge",
      .overlayTex = "assets/block/machines/centrifuge_overlay.png",
      .recipeId = CENT_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Centrifuge Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CentrifugeInit);
