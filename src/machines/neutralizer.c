#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define NEUTRAL_IN_SLOT 0
#define NEUTRAL_SLAG_SLOT 1
#define NEUTRAL_TANK_IN 0
#define NEUTRAL_TANK_OUT 1
#define NEUTRAL_RECIPE_ID "neutralizer"

static MachineSlot slots[] = {
    [NEUTRAL_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [NEUTRAL_SLAG_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void NeutralizerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Neutralizer",
      .overlayTex = "assets/block/machines/mixer_overlay.png",
      .recipeId = NEUTRAL_RECIPE_ID,
      .minTier = VOLT_EV,
      .slots = slots,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
          },
      .defaultTime = 150,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, NeutralizerInit);
