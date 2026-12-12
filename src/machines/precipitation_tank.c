#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define PRECIP_IN_SLOT 0
#define PRECIP_OUT_SLOT 1
#define PRECIP_TANK_IN 0
#define PRECIP_TANK_OUT 1
#define PRECIP_RECIPE_ID "precipitation_tank"
#define PRECIP_TANK_CAPACITY 4000u

static MachineSlot slots[2] = {
      [PRECIP_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [PRECIP_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void PrecipitationTankInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Precipitation Tank",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = PRECIP_RECIPE_ID,
      .minTier = VOLT_HV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 3,
      .fluidTanks = {
          [0] = {.capacity = PRECIP_TANK_CAPACITY, .input = true},
          [1] = {.capacity = PRECIP_TANK_CAPACITY, .input = true},
          [2] = {.capacity = PRECIP_TANK_CAPACITY, .output = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, PrecipitationTankInit);
