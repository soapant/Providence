#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CRYSTAL_IN_SLOT 0
#define CRYSTAL_OUT_SLOT 1
#define CRYSTAL_TANK_IN 0
#define CRYSTAL_RECIPE_ID "crystallizer"

static MachineSlot slots[] = {
    [CRYSTAL_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [CRYSTAL_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
    {.role = MACHINE_SLOT_NONE},
};

static void CrystallizerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Crystallizer",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = CRYSTAL_RECIPE_ID,
      .minTier = VOLT_EV,
      .slots = slots,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
          },
      .defaultTime = 600,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystallizerInit);
