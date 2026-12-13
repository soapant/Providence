#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define TAR_IN_SLOT 0
#define TAR_OUT_SLOT 1
#define TAR_TANK_IN_A 0
#define TAR_TANK_IN_B 1
#define TAR_TANK_OUT_A 2
#define TAR_TANK_OUT_B 3
#define TAR_TANK_OUT_C 4
#define TAR_TANK_OUT_D 5
#define TAR_RECIPE_ID "tar_processing_unit"

static MachineSlot slots[2] = {
    [TAR_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
    [TAR_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void TarProcessingUnitInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Tar Processing Unit",
      .overlayTex = "assets/block/machines/chemical_bath_overlay.png",
      .recipeId = TAR_RECIPE_ID,
      .minTier = VOLT_MV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 6,
      .fluidTanks =
          {
              [0] = {.input = true},
              [1] = {.input = true},
              [2] = {.output = true},
              [3] = {.output = true},
              [4] = {.output = true},
              [5] = {.output = true},
          },
      .defaultTime = 300,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, TarProcessingUnitInit);
