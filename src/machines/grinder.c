#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define GRINDER_RECIPE_ID "grinder"

static MachineSlot grinderSlots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_INPUT},
    [2] = {.role = MACHINE_SLOT_INPUT},
    [3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void GrinderInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Grinder",
      .overlayTex = "assets/block/machines/grinder_overlay.png",
      .recipeId = GRINDER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = grinderSlots,
      .slotCount = 4,
      .inputSlots = 3,
      .outputSlots = 1,
      .fluidTankCount = 1,
      .fluidTanks =
          {
              [0] = {.input = true},
          },
      .defaultTime = 120,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, GrinderInit);
