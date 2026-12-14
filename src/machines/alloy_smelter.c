#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ALLOY_SMELTER_RECIPE_ID "alloy_smelter"

static MachineSlot alloySmelterSlots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_INPUT},
    [2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void AlloySmelterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Alloy Smelter",
      .overlayTex = "assets/block/machines/alloy_smelter_overlay.png",
      .recipeId = ALLOY_SMELTER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = alloySmelterSlots,
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, AlloySmelterInit);
