#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WINDING_MACHINE_RECIPE_ID "winding_machine"

static MachineSlot windingMachineSlots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_INPUT},
    [2] = {.role = MACHINE_SLOT_INPUT},
    [3] = {.role = MACHINE_SLOT_INPUT},
    [4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void WindingMachineInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Winding Machine",
      .overlayTex = "assets/block/machines/winding_machine_overlay.png",
      .recipeId = WINDING_MACHINE_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = windingMachineSlots,
      .slotCount = 5,
      .inputSlots = 4,
      .outputSlots = 1,
      .fluidTankCount = 1,
      .fluidTanks =
          {
              [0] = {.input = true},
          },
      .defaultTime = 100,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WindingMachineInit);
