#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define QUENCH_OUT_SLOT 0
#define QUENCH_TANK_IN_A 0
#define QUENCH_TANK_IN_B 1
#define QUENCH_TANK_OUT_A 2
#define QUENCH_TANK_OUT_B 3
#define QUENCH_TANK_OUT_C 4
#define QUENCH_RECIPE_ID "quenching_tower"
#define QUENCH_TANK_CAPACITY 4000u

static void QuenchingTowerTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 60);
}

static void QuenchingTowerInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[1] = {
      [QUENCH_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Quenching Tower";
  def.overlayTex = "assets/block/machines/mixer_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 1;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 5;
  for (int i = QUENCH_TANK_IN_A; i <= QUENCH_TANK_IN_B; i++) {
    def.machine.fluidTanks[i].capacity = QUENCH_TANK_CAPACITY;
    def.machine.fluidTanks[i].input = true;
  }
  for (int i = QUENCH_TANK_OUT_A; i <= QUENCH_TANK_OUT_C; i++) {
    def.machine.fluidTanks[i].capacity = QUENCH_TANK_CAPACITY;
    def.machine.fluidTanks[i].output = true;
  }
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = QUENCH_RECIPE_ID;
  def.machine.tickFn = QuenchingTowerTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, QuenchingTowerInit);
