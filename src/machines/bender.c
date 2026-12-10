#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define BENDER_IN_SLOT 0
#define BENDER_OUT_SLOT 1
#define BENDER_RECIPE_ID "bender"

static MachineSlot benderSlots[] = {
      [BENDER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [BENDER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void BenderInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Bender",
      .overlayTex = "assets/block/machines/bender_overlay.png",
      .recipeId = BENDER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = benderSlots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 0,
      .defaultTime = 20,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BenderInit);
