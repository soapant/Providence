#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ORE_WASHER_RECIPE_ID "ore_washer"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void OreWasherInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Ore Washer",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = ORE_WASHER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Washing Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, OreWasherInit);
