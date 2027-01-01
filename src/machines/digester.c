#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define DIGESTER_RECIPE_ID "digester"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void DigesterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Digester",
      .overlayTex = "assets/block/machines/digester_overlay.png",
      .recipeId = DIGESTER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Chemical Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DigesterInit);
