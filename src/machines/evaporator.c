#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define EVAP_RECIPE_ID "evaporator"

static MachineSlot slots[] = {
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void EvaporatorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Evaporator",
      .overlayTex = "assets/block/machines/evaporator_overlay.png",
      .recipeId = EVAP_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
              {.output = true},
          },
      .defaultTime = 220,
      .multiblockCasing = "Evaporating Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, EvaporatorInit);
