#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define EVAP_OUT_SLOT 0
#define EVAP_TANK_IN 0
#define EVAP_TANK_OUT_A 1
#define EVAP_TANK_OUT_B 2
#define EVAP_RECIPE_ID "evaporator"

static MachineSlot slots[1] = {
    [EVAP_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void EvaporatorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Evaporator",
      .overlayTex = "assets/block/machines/fluid_heater_overlay.png",
      .recipeId = EVAP_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .slotCount = 1,
      .inputSlots = 0,
      .outputSlots = 1,
      .fluidTankCount = 3,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.output = true},
              [2] = {.output = true},
          },
      .defaultTime = 220,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, EvaporatorInit);
