#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CAST_RECIPE_ID "casting_machine"

static MachineSlot slots[] = {
    {.role = MACHINE_SLOT_NONCONSUMABLE},
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void CastingMachineInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Casting Machine",
      .overlayTex = "assets/block/machines/casting_machine_overlay.png",
      .recipeId = CAST_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Casting Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CastingMachineInit);
