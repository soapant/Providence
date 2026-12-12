#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define EXTRUDER_IN_A_SLOT 0
#define EXTRUDER_IN_B_SLOT 1
#define EXTRUDER_MOLD_SLOT 2
#define EXTRUDER_OUT_SLOT 3
#define EXTRUDER_RECIPE_ID "extruder"

static MachineSlot extruderSlots[] = {
      [EXTRUDER_IN_A_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [EXTRUDER_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [EXTRUDER_MOLD_SLOT] = {.role = MACHINE_SLOT_NONCONSUMABLE},
      [EXTRUDER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void ExtruderInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Extruder",
      .overlayTex = "assets/block/machines/extruder_overlay.png",
      .recipeId = EXTRUDER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = extruderSlots,
      .slotCount = 4,
      .inputSlots = 2,
      .outputSlots = 1,
      .fluidTankCount = 0,
      .defaultTime = 20,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ExtruderInit);
