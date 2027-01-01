#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ALLOY_SMELTER_RECIPE_ID "alloy_smelter"

static MachineSlot alloySmelterSlots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void AlloySmelterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Alloy Smelter",
      .overlayTex = "assets/block/machines/alloy_smelter_overlay.png",
      .recipeId = ALLOY_SMELTER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = alloySmelterSlots,
      .defaultTime = 200,
      .multiblockCasing = "Smelting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, AlloySmelterInit);
