#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CHIPPER_RECIPE_ID "chipper"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void ChipperInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Chipper",
      .overlayTex = "assets/block/machines/chipper_overlay.png",
      .recipeId = CHIPPER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .defaultTime = 600,
      .multiblockCasing = "Chipping Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ChipperInit);
