#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define BENDER_RECIPE_ID "bender"

static MachineSlot benderSlots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void BenderInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Bender",
      .overlayTex = "assets/block/machines/bender_overlay.png",
      .recipeId = BENDER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = benderSlots,
      .defaultTime = 60,
      .multiblockCasing = "Bending Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BenderInit);
