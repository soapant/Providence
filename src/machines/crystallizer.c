#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CRYSTAL_RECIPE_ID "crystallizer"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void CrystallizerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Crystallizer",
      .overlayTex = "assets/block/machines/crystallizer_overlay.png",
      .recipeId = CRYSTAL_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 600,
      .multiblockCasing = "Crystallizing Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystallizerInit);
