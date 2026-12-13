#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define GRINDER_RECIPE_ID "grinder"
#define GRINDER_TANK_CAPACITY 4000u

static MachineSlot grinderSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void GrinderInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Grinder",
      .overlayTex = "assets/block/machines/grinder_overlay.png",
      .recipeId = GRINDER_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = grinderSlots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 1,
      .fluidTanks = {
          [0] = {.capacity = GRINDER_TANK_CAPACITY, .input = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, GrinderInit);
