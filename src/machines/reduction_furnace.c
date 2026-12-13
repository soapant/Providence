#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define REDUCTION_IN_SLOT 0
#define REDUCTION_REDUCTANT_SLOT 1
#define REDUCTION_OUT_SLOT 2
#define REDUCTION_SLAG_SLOT 3
#define REDUCTION_TANK_OUT 0
#define REDUCTION_RECIPE_ID "reduction_furnace"
#define REDUCTION_TANK_CAPACITY 4000u

static MachineSlot slots[4] = {
      [REDUCTION_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [REDUCTION_REDUCTANT_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [REDUCTION_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [REDUCTION_SLAG_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void ReductionFurnaceInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Reduction Furnace",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = REDUCTION_RECIPE_ID,
      .minTier = VOLT_EV,
      .slots = slots,
      .slotCount = 4,
      .inputSlots = 2,
      .outputSlots = 2,
      .fluidTankCount = 1,
      .fluidTanks = {
          [0] = {.capacity = REDUCTION_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 400,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ReductionFurnaceInit);
