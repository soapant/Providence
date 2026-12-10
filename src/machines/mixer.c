#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define MIXER_IN_SLOT 0
#define MIXER_OUT_SLOT 1
#define MIXER_TANK_IN_A 0
#define MIXER_TANK_IN_B 1
#define MIXER_TANK_IN_C 2
#define MIXER_TANK_OUT 3
#define MIXER_RECIPE_ID "mixer"
#define MIXER_TANK_CAPACITY 4000u

static void MixerTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void MixerInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [MIXER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [MIXER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_LV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Mixer";
  def.overlayTex = "assets/block/machines/kinetic_mixer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 4;
  for (int i = MIXER_TANK_IN_A; i <= MIXER_TANK_IN_C; i++) {
    def.machine.fluidTanks[i].capacity = MIXER_TANK_CAPACITY;
    def.machine.fluidTanks[i].input = true;
  }
  def.machine.fluidTanks[MIXER_TANK_OUT].capacity = MIXER_TANK_CAPACITY;
  def.machine.fluidTanks[MIXER_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = MIXER_RECIPE_ID;
  def.machine.tickFn = MixerTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MixerInit);
