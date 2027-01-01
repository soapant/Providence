#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define LITHOGRAPHY_MACHINE_RECIPE_ID "lithography_machine"

static MachineSlot lithographyMachineSlots[] = {
    MACHINE_SLOT_IN,
    {.role = MACHINE_SLOT_NONCONSUMABLE},
    {.role = MACHINE_SLOT_NONCONSUMABLE},
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void LithographyMachineInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Lithography Machine",
      .overlayTex = "assets/block/machines/lithography_machine_overlay.png",
      .recipeId = LITHOGRAPHY_MACHINE_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = lithographyMachineSlots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 1200,
      .multiblockCasing = "Precision Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LithographyMachineInit);
