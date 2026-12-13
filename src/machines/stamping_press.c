#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define STAMPING_PRESS_RECIPE_ID "stamping_press"

static MachineSlot stampingPressSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void StampingPressInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Stamping Press",
      .overlayTex = "assets/block/machines/stamping_press_overlay.png",
      .recipeId = STAMPING_PRESS_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = stampingPressSlots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 0,
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, StampingPressInit);
