#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define LATHE_RECIPE_ID "lathe"

static MachineSlot latheSlots[] = {
    [0] = {.role = MACHINE_SLOT_INPUT},
    [1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void LatheInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Lathe",
      .overlayTex = "assets/block/machines/lathe_overlay.png",
      .recipeId = LATHE_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = latheSlots,
      .fluidTanks =
          {
              [0] = {.input = true},
          },
      .defaultTime = 100,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LatheInit);
