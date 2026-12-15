#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define SOLIDIFIER_IN_SLOT 0
#define SOLIDIFIER_OUT_SLOT 1
#define SOLIDIFIER_RECIPE_ID "solidifier"

static MachineSlot slots[] = {
    [SOLIDIFIER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [SOLIDIFIER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void SolidifierInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Fluid Solidifier",
      .overlayTex = "assets/block/machines/fluid_solidifier_overlay.png",
      .recipeId = SOLIDIFIER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .fluidTanks =
          {
              [0] = {.input = true},
          },
      .defaultTime = 120,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, SolidifierInit);
