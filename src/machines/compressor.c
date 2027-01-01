#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COMPRESSOR_RECIPE_ID "compressor"

static MachineSlot slots[] = {
    MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT,
    MACHINE_SLOT_END,
};

static void CompressorInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Compressor",
      .overlayTex = "assets/block/machines/compressor_overlay.png",
      .recipeId = COMPRESSOR_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = slots,
      .defaultTime = 300,
      .multiblockCasing = "Compressing Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CompressorInit);
