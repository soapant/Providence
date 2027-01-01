#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define MAGNETIC_SEPARATOR_RECIPE_ID "magnetic_separator"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_OUT,
    MACHINE_SLOT_OUT, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void MagneticSeparatorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Magnetic Separator",
      .overlayTex = "assets/block/machines/magnetic_separator_overlay.png",
      .recipeId = MAGNETIC_SEPARATOR_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .defaultTime = 200,
      .multiblockCasing = "Magnetic Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MagneticSeparatorInit);
