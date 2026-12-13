#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define LITHOGRAPHY_MACHINE_RECIPE_ID "lithography_machine"

static MachineSlot lithographyMachineSlots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_NONCONSUMABLE},
    [2] = {.role = MACHINE_SLOT_NONCONSUMABLE},
    [3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void LithographyMachineInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Lithography Machine",
      .overlayTex = "assets/block/machines/lithography_machine_overlay.png",
      .recipeId = LITHOGRAPHY_MACHINE_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = lithographyMachineSlots,
      .slotCount = 4,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 1,
      .fluidTanks =
          {
              [0] = {.input = true},
          },
      .defaultTime = 1200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LithographyMachineInit);
