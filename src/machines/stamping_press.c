#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define STAMPING_PRESS_RECIPE_ID "stamping_press"

static MachineSlot stampingPressSlots[] = {
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void StampingPressInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Stamping Press",
      .overlayTex = "assets/block/machines/stamping_press_overlay.png",
      .recipeId = STAMPING_PRESS_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = stampingPressSlots,
      .defaultTime = 40,
      .multiblockCasing = "Stamping Press Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, StampingPressInit);
