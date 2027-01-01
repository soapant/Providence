#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define EXTRACTOR_RECIPE_ID "extractor"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void CrystallizerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Extractor",
      .overlayTex = "assets/block/machines/extractor_overlay.png",
      .recipeId = EXTRACTOR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .defaultTime = 600,
      .multiblockCasing = "Extracting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystallizerInit);
