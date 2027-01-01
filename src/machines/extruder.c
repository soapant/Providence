#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define EXTRUDER_RECIPE_ID "extruder"

static MachineSlot extruderSlots[] = {
    MACHINE_SLOT_IN,
    {.role = MACHINE_SLOT_NONCONSUMABLE},
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void ExtruderInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Extruder",
      .overlayTex = "assets/block/machines/extruder_overlay.png",
      .recipeId = EXTRUDER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = extruderSlots,
      .defaultTime = 80,
      .multiblockCasing = "Extruding Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ExtruderInit);
