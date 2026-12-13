#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ORE_WASHER_IN_SLOT 0
#define ORE_WASHER_OUT_SLOT 1
#define ORE_WASHER_TAILINGS_SLOT 2
#define ORE_WASHER_TANK_IN 0
#define ORE_WASHER_TANK_OUT 1
#define ORE_WASHER_RECIPE_ID "ore_washer"
#define ORE_WASHER_TANK_CAPACITY 4000u

static MachineSlot slots[3] = {
      [ORE_WASHER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [ORE_WASHER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [ORE_WASHER_TAILINGS_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void OreWasherInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Ore Washer",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = ORE_WASHER_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .slotCount = 3,
      .inputSlots = 1,
      .outputSlots = 2,
      .fluidTankCount = 2,
      .fluidTanks = {
          [0] = {.capacity = ORE_WASHER_TANK_CAPACITY, .input = true},
          [1] = {.capacity = ORE_WASHER_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, OreWasherInit);
