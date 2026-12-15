#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COND_OUT_SLOT 0
#define COND_TANK_IN 0
#define COND_TANK_OUT 1
#define COND_RECIPE_ID "condenser"

static MachineSlot slots[] = {
    [COND_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void CondenserInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Condenser",
      .overlayTex = "assets/block/machines/condenser_overlay.png",
      .recipeId = COND_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
          },
      .defaultTime = 100,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CondenserInit);
