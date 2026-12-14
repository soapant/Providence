#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CHIPPER_IN_SLOT 0
#define CHIPPER_OUT_SLOT 1
#define CHIPPER_TANK_IN 0
#define CHIPPER_RECIPE_ID "extractor"

static MachineSlot slots[2] = {
    [CHIPPER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [CHIPPER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void ChipperInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Chipper",
      .overlayTex = "assets/block/machines/macerator_overlay.png",
      .recipeId = CHIPPER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .defaultTime = 600,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ChipperInit);
