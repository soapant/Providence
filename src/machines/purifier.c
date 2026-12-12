#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define PURIFY_IN_SLOT 0
#define PURIFY_OUT_SLOT 1
#define PURIFY_TANK_IN 0
#define PURIFY_TANK_OUT 1
#define PURIFY_TANK_CAPACITY 4000u
#define PURIFY_RECIPE_ID "purifier"

static MachineSlot slots[2] = {
      [PURIFY_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [PURIFY_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void PurifierInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Purifier",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = PURIFY_RECIPE_ID,
      .minTier = VOLT_EV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 2,
      .fluidTanks = {
          [0] = {.capacity = PURIFY_TANK_CAPACITY, .input = true},
          [1] = {.capacity = PURIFY_TANK_CAPACITY, .output = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, PurifierInit);
