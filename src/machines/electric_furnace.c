#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ELECTRIC_FURNACE_RECIPE_ID "electric_furnace"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void ElectricFurnaceInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Electric Furnace",
      .overlayTex = "assets/block/machines/electric_furnace_overlay.png",
      .recipeId = ELECTRIC_FURNACE_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .defaultTime = 200,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, ElectricFurnaceInit);
