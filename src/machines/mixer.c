#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define MIXER_TANK_IN_A 0
#define MIXER_TANK_IN_B 1
#define MIXER_TANK_IN_C 2
#define MIXER_TANK_OUT 3
#define MIXER_RECIPE_ID "mixer"
#define MIXER_TANK_CAPACITY 4000u

static MachineSlot slots[5] = {
      [0] = {.role = MACHINE_SLOT_INPUT},
      [1] = {.role = MACHINE_SLOT_INPUT},
      [2] = {.role = MACHINE_SLOT_INPUT},
      [3] = {.role = MACHINE_SLOT_INPUT},
      [4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
};

static void MixerInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Mixer",
      .overlayTex = "assets/block/machines/kinetic_mixer_overlay.png",
      .recipeId = MIXER_RECIPE_ID,
      .minTier = VOLT_LV,
      .slots = slots,
      .slotCount = 5,
      .inputSlots = 4,
      .outputSlots = 1,
      .fluidTankCount = 4,
      .fluidTanks = {
          [0] = {.capacity = MIXER_TANK_CAPACITY, .input = true},
          [1] = {.capacity = MIXER_TANK_CAPACITY, .input = true},
          [2] = {.capacity = MIXER_TANK_CAPACITY, .input = true},
          [3] = {.capacity = MIXER_TANK_CAPACITY, .output = true},
      },
      .defaultTime = 100,
  };
  Machine_RegisterSimple(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MixerInit);
