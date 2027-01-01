#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CHEM_RECIPE_ID "chemical_reactor"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void ChemicalReactorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Chemical Reactor",
      .overlayTex = "assets/block/machines/chemical_reactor_overlay.png",
      .recipeId = CHEM_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.input = true},
              {.output = true},
              {.output = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Chemical Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ChemicalReactorInit);
