#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define ASSEMBLER_RECIPE_ID "assembler"

static MachineSlot assemblerSlots[] = {
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_IN, MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void AssemblerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Assembler",
      .overlayTex = "assets/block/machines/assembler_overlay.png",
      .recipeId = ASSEMBLER_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = assemblerSlots,
      .fluidTanks =
          {
              {.input = true},
              {.input = true},
              {.input = true},
          },
      .defaultTime = 140,
      .multiblockCasing = "Assembling Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, AssemblerInit);
