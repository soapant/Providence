#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WINDING_MACHINE_RECIPE_ID "winding_machine"

static MachineSlot windingMachineSlots[] = {
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void WindingMachineInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Winding Machine",
      .overlayTex = "assets/block/machines/winding_machine_overlay.png",
      .recipeId = WINDING_MACHINE_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = windingMachineSlots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 100,
      .multiblockCasing = "Winding Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WindingMachineInit);
