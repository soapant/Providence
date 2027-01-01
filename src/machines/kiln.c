#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define KILN_RECIPE_ID "kiln"

static MachineSlot kilnSlots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void KilnInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Kiln",
      .overlayTex = "assets/block/machines/kiln_overlay.png",
      .recipeId = KILN_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = kilnSlots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Roasting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, KilnInit);
