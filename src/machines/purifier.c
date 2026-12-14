#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define PURIFY_IN_SLOT 0
#define PURIFY_OUT_SLOT 1
#define PURIFY_TANK_IN 0
#define PURIFY_TANK_OUT 1
#define PURIFY_RECIPE_ID "purifier"

static MachineSlot slots[] = {
    [PURIFY_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [PURIFY_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void PurifierInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Purifier",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = PURIFY_RECIPE_ID,
      .minTier = VOLT_EV,
      .slots = slots,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
          },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, PurifierInit);
