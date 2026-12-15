#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ROAST_IN_SLOT 0
#define ROAST_OUT_A_SLOT 1
#define ROAST_OUT_B_SLOT 2
#define ROAST_IN_B_SLOT 3
#define ROAST_GAS_IN 0
#define ROAST_GAS_OUT_A 1
#define ROAST_GAS_OUT_B 2
#define ROAST_RECIPE_ID "roaster"

static MachineSlot slots[] = {
    [ROAST_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [ROAST_OUT_A_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    [ROAST_OUT_B_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    [ROAST_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
    {.role = MACHINE_SLOT_NONE},
};

static void RoasterInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Roaster",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = ROAST_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
              [2] = {.output = true},
              [3] = {.input = true},
              [4] = {.output = true},
          },
      .defaultTime = 120,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, RoasterInit);
