#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CRYSTAL_IN_SLOT 0
#define CRYSTAL_OUT_SLOT 1
#define CRYSTAL_TANK_IN 0
#define CRYSTAL_RECIPE_ID "crystallizer"
#define CRYSTAL_TANK_CAPACITY 4000u

static MachineSlot slots[2] = {
      [CRYSTAL_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CRYSTAL_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void CrystallizerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Crystallizer",
      .overlayTex = "assets/block/machines/ore_washer_overlay.png",
      .recipeId = CRYSTAL_RECIPE_ID,
      .minTier = VOLT_EV,
      .slots = slots,
      .slotCount = 2,
      .inputSlots = 1,
      .outputSlots = 1,
      .fluidTankCount = 2,
      .fluidTanks = {
          [0] = {.capacity = CRYSTAL_TANK_CAPACITY, .input = true},
          [1] = {.capacity = CRYSTAL_TANK_CAPACITY, .output = true},
      },
      .defaultTime = TICK_HZ,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CrystallizerInit);
