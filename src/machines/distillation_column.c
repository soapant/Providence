#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COLUMN_RECIPE_ID "distillation_column"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void DistillationColumnInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Distillation Column",
      .overlayTex = "assets/block/machines/distillation_column_overlay.png",
      .recipeId = COLUMN_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.input = true},
              {.output = true},
              {.output = true},
              {.output = true},
              {.output = true},
              {.output = true},
              {.output = true},
          },
      .defaultTime = 400,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DistillationColumnInit);
