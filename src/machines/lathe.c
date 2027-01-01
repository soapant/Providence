#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define LATHE_RECIPE_ID "lathe"

static MachineSlot latheSlots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void LatheInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Lathe",
      .overlayTex = "assets/block/machines/lathe_overlay.png",
      .recipeId = LATHE_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = latheSlots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 100,
      .multiblockCasing = "Lathe Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LatheInit);
