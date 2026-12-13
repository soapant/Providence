#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WAFER_SAW_RECIPE_ID "wafer_saw"

static MachineSlot waferSawSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_INPUT},
      [2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void WaferSawInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Wafer Saw",
      .overlayTex = "assets/block/machines/wafer_saw_overlay.png",
      .recipeId = WAFER_SAW_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = waferSawSlots,
      .slotCount = 3,
      .inputSlots = 2,
      .outputSlots = 1,
      .fluidTankCount = 0,
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WaferSawInit);
