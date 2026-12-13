#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CRYSTAL_PULLER_RECIPE_ID "crystal_puller"
#define CRYSTAL_PULLER_TANK_CAPACITY 4000u

static MachineSlot crystalPullerSlots[] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_INPUT},
      [2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void CrystalPullerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Crystal Puller",
      .overlayTex = "assets/block/machines/crystal_puller_overlay.png",
      .recipeId = CRYSTAL_PULLER_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = crystalPullerSlots,
      .slotCount = 3,
      .inputSlots = 2,
      .outputSlots = 1,
      .fluidTankCount = 1,
      .fluidTanks = {
          [0] = {.capacity = CRYSTAL_PULLER_TANK_CAPACITY, .input = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystalPullerInit);
