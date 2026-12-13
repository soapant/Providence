#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define HYDRAULIC_PRESS_RECIPE_ID "hydraulic_press"

static MachineSlot hydraulicPressSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_INPUT},
      [2] = {.role = MACHINE_SLOT_INPUT},
      [3] = {.role = MACHINE_SLOT_INPUT},
      [4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void HydraulicPressInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Hydraulic Press",
      .overlayTex = "assets/block/machines/hydraulic_press_overlay.png",
      .recipeId = HYDRAULIC_PRESS_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = hydraulicPressSlots,
      .slotCount = 5,
      .inputSlots = 4,
      .outputSlots = 1,
      .fluidTankCount = 0,
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, HydraulicPressInit);
