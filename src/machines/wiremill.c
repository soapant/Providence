#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WIREMILL_IN_SLOT 0
#define WIREMILL_OUT_SLOT 1
#define WIREMILL_RECIPE_ID "wiremill"

static MachineSlot wiremillSlots[] = {
      [WIREMILL_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [WIREMILL_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void WiremillInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Wiremill",
      .overlayTex = "assets/block/machines/wiremill_overlay.png",
      .recipeId = WIREMILL_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = wiremillSlots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 0,
      .defaultTime = 20,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WiremillInit);
