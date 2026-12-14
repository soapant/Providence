#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FILTER_OUT_SLOT 0
#define FILTER_TANK_IN 0
#define FILTER_TANK_OUT 1
#define FILTER_TANK_OUT2 2
#define FILTER_RECIPE_ID "filter_press"

static MachineSlot slots[1] = {
    [FILTER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void FilterPressInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Filter Press",
      .overlayTex = "assets/block/machines/sifter_overlay.png",
      .recipeId = FILTER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .slotCount = 1,
      .inputSlots = 0,
      .outputSlots = 1,
      .fluidTankCount = 3,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
              [2] = {.output = true},
          },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FilterPressInit);
