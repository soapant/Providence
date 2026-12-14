#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FILTER_PRESS_IN_SLOT 0
#define FILTER_PRESS_OUT_SLOT 1
#define FILTER_PRESS_RECIPE_ID "filter_press"

static MachineSlot slots[3] = {
    [FILTER_PRESS_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [FILTER_PRESS_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void FilterPressInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Filter Press",
      .overlayTex = "assets/block/machines/sifter_overlay.png",
      .recipeId = FILTER_PRESS_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 2,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
          },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FilterPressInit);
