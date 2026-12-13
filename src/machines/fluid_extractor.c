#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define FLUID_EXTRACTOR_IN_SLOT 0
#define FLUID_EXTRACTOR_MOLD_SLOT 1
#define FLUID_EXTRACTOR_RECIPE_ID "fluid_extractor"
#define FLUID_EXTRACTOR_TANK_CAPACITY 4000u

static MachineSlot slots[] = {
      [FLUID_EXTRACTOR_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [FLUID_EXTRACTOR_MOLD_SLOT] = {.role = MACHINE_SLOT_NONCONSUMABLE},
};

static void FluidExtractorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Fluid Extractor",
      .overlayTex = "assets/block/machines/fluid_heater_overlay.png",
      .recipeId = FLUID_EXTRACTOR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 0,
      .fluidTankCount = 1,
      .fluidTanks = {
          [0] = {.capacity = FLUID_EXTRACTOR_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 100,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, FluidExtractorInit);
