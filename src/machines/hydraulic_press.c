#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define HYDRAULIC_PRESS_RECIPE_ID "hydraulic_press"

static MachineSlot hydraulicPressSlots[] = {
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void HydraulicPressInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Hydraulic Press",
      .overlayTex = "assets/block/machines/hydraulic_press_overlay.png",
      .recipeId = HYDRAULIC_PRESS_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = hydraulicPressSlots,
      .defaultTime = 120,
      .multiblockCasing = "Hydraulic Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, HydraulicPressInit);
