#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define LATHE_RECIPE_ID "lathe"

static MachineSlot latheSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_INPUT},
      [2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void LatheInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Lathe",
      .overlayTex = "assets/block/machines/lathe_overlay.png",
      .recipeId = LATHE_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = latheSlots,
      .slotCount = 3,
      .inputSlots = 2,
      .outputSlots = 1,
      .fluidTankCount = 0,
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, LatheInit);
