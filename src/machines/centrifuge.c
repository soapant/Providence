#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CENT_IN_SLOT 0
#define CENT_OUT_SLOT 1
#define CENT_OUTPUT_COUNT 6
#define CENT_TANK_IN 0
#define CENT_TANK_OUT 1
#define CENT_RECIPE_ID "centrifuge"
#define CENT_TANK_CAPACITY 4000u

static MachineSlot slots[1 + CENT_OUTPUT_COUNT] = {
      [CENT_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CENT_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 5] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void CentrifugeInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Centrifuge",
      .overlayTex = "assets/block/machines/centrifuge_overlay.png",
      .recipeId = CENT_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .slotCount = 1 + CENT_OUTPUT_COUNT,
      .inputSlots = 1,
      .outputSlots = CENT_OUTPUT_COUNT,
      .fluidTankCount = 2,
      .fluidTanks = {
          [0] = {.capacity = CENT_TANK_CAPACITY, .input = true},
          [1] = {.capacity = CENT_TANK_CAPACITY, .output = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CentrifugeInit);
