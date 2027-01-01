#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FILTER_PRESS_RECIPE_ID "filter_press"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void FilterPressInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Filter Press",
      .overlayTex = "assets/block/machines/filter_press_overlay.png",
      .recipeId = FILTER_PRESS_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Filter Press Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FilterPressInit);
