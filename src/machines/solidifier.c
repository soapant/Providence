#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define SOLIDIFIER_RECIPE_ID "solidifier"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void SolidifierInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Fluid Solidifier",
      .overlayTex = "assets/block/machines/solidifier_overlay.png",
      .recipeId = SOLIDIFIER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 120,
      .multiblockCasing = "Solidifing Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, SolidifierInit);
