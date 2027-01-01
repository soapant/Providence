#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WIREMILL_RECIPE_ID "wiremill"

static MachineSlot wiremillSlots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void WiremillInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Wiremill",
      .overlayTex = "assets/block/machines/wiremill_overlay.png",
      .recipeId = WIREMILL_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = wiremillSlots,
      .defaultTime = 80,
      .multiblockCasing = "Wiremilling Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WiremillInit);
