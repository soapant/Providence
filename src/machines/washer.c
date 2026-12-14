#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WASHER_IN_SLOT 0
#define WASHER_OUT_SLOT 1
#define WASHER_TAILINGS_SLOT 2
#define WASHER_TANK_IN 0
#define WASHER_TANK_OUT 1
#define WASHER_RECIPE_ID "washer"

static MachineSlot slots[3] = {
    [WASHER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [WASHER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void WasherInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Washer",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = WASHER_RECIPE_ID,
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

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WasherInit);
