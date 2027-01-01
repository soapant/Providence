#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CRYSTAL_PULLER_RECIPE_ID "crystal_puller"

static MachineSlot crystalPullerSlots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void CrystalPullerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Crystal Puller",
      .overlayTex = "assets/block/machines/crystal_puller_overlay.png",
      .recipeId = CRYSTAL_PULLER_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = crystalPullerSlots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 1200,
      .multiblockCasing = "Crystallizing Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystalPullerInit);
