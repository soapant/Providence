#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define EXTRACTOR_IN_SLOT 0
#define EXTRACTOR_OUT_SLOT 1
#define EXTRACTOR_TANK_IN 0
#define EXTRACTOR_RECIPE_ID "extractor"

static MachineSlot slots[2] = {
    [EXTRACTOR_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [EXTRACTOR_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void CrystallizerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Extractor",
      .overlayTex = "assets/block/machines/extractor_overlay.png",
      .recipeId = EXTRACTOR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .defaultTime = 600,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystallizerInit);
