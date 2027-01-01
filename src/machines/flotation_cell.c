#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FLOTATION_CELL_RECIPE_ID "flotation_cell"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_OUT, MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void FlotationCellInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Flotation Cell",
      .overlayTex = "assets/block/machines/flotation_cell_overlay.png",
      .recipeId = FLOTATION_CELL_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.input = true},
              {.output = true},
          },
      .defaultTime = 200,
      .multiblockCasing = "Flotation Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FlotationCellInit);
