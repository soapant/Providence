#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CAST_MOLD_SLOT 0
#define CAST_OUT_SLOT 1
#define CAST_TANK_IN 0
#define CAST_RECIPE_ID "casting_machine"
#define CAST_TANK_CAPACITY 4000u

static MachineSlot slots[2] = {
      [CAST_MOLD_SLOT] = {.role = MACHINE_SLOT_NONCONSUMABLE},
      [CAST_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void CastingMachineInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Casting Machine",
      .overlayTex = "assets/block/machines/fluid_solidifier_overlay.png",
      .recipeId = CAST_RECIPE_ID,
      .minTier = VOLT_UV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 0,
      .outputSlots = 1,
      .fluidTankCount = 1,
      .fluidTanks = {
          [0] = {.capacity = CAST_TANK_CAPACITY, .input = true},
      },
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CastingMachineInit);
