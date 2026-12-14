#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define DRYER_IN_SLOT 0
#define DRYER_OUT_SLOT 1
#define DRYER_RECIPE_ID "dryer"

static MachineSlot slots[3] = {
    [DRYER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [DRYER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void DryerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Dryer",
      .overlayTex = "assets/block/machines/fermenter_overlay.png",
      .recipeId = DRYER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 2,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
          },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DryerInit);
