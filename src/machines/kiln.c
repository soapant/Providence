#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define KILN_RECIPE_ID "kiln"

static MachineSlot kilnSlots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_INPUT},
    [2] = {.role = MACHINE_SLOT_INPUT},
    [3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void KilnInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Kiln",
      .overlayTex = "assets/block/machines/kiln_overlay.png",
      .recipeId = KILN_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = kilnSlots,
      .fluidTanks =
          {
              [0] = {.output = true},
          },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, KilnInit);
