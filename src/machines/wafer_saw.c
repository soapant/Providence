#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WAFER_SAW_RECIPE_ID "wafer_saw"

static MachineSlot waferSawSlots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void WaferSawInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Wafer Saw",
      .overlayTex = "assets/block/machines/wafer_saw_overlay.png",
      .recipeId = WAFER_SAW_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = waferSawSlots,
      .fluidTanks =
          {
              {.input = true},
          },
      .defaultTime = 400,
      .multiblockCasing = "Precision Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WaferSawInit);
