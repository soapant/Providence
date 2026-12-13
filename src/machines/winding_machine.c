#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WINDING_MACHINE_RECIPE_ID "winding_machine"
#define WINDING_MACHINE_TANK_CAPACITY 4000u

static MachineSlot windingMachineSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void WindingMachineInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Winding Machine",
      .overlayTex = "assets/block/machines/winding_machine_overlay.png",
      .recipeId = WINDING_MACHINE_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = windingMachineSlots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 1,
      .fluidTanks = {
          [0] = {.capacity = WINDING_MACHINE_TANK_CAPACITY, .input = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WindingMachineInit);
