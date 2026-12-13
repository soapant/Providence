#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ACID_OUT_SLOT 0
#define ACID_TANK_SO2 0
#define ACID_TANK_O2 1
#define ACID_TANK_WATER 2
#define ACID_TANK_OUT 3
#define ACID_RECIPE_ID "acid_plant"

static MachineSlot slots[1] = {
    [ACID_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void AcidPlantInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Acid Plant",
      .overlayTex = "assets/block/machines/chemical_reactor_overlay.png",
      .recipeId = ACID_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .slotCount = 1,
      .inputSlots = 0,
      .outputSlots = 1,
      .fluidTankCount = 4,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.input = true},
              [2] = {.input = true},
              [3] = {.output = true},
          },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, AcidPlantInit);
