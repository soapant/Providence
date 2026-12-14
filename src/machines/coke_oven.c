#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COKE_RECIPE_ID "coke_oven"

static MachineSlot slots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_INPUT},
    [2] = {.role = MACHINE_SLOT_INPUT},
    [3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    [4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void CokeOvenInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Coke Oven",
      .overlayTex = "assets/block/machines/furnace_overlay.png",
      .recipeId = COKE_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .fluidTanks =
          {
              [0] = {.output = true},
              [1] = {.output = true},
          },
      .defaultTime = 1200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CokeOvenInit);
