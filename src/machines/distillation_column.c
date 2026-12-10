#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define COLUMN_IN_A_SLOT 0
#define COLUMN_IN_B_SLOT 1
#define COLUMN_OUT_A_SLOT 2
#define COLUMN_OUT_B_SLOT 3
#define COLUMN_TANK_IN_A 0
#define COLUMN_TANK_IN_B 1
#define COLUMN_TANK_IN_C 2
#define COLUMN_TANK_OUT_A 3
#define COLUMN_TANK_OUT_B 4
#define COLUMN_TANK_OUT_C 5
#define COLUMN_TANK_OUT_D 6
#define COLUMN_RECIPE_ID "distillation_column"
#define COLUMN_TANK_CAPACITY 4000u

static void DistillationColumnTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 100);
}

static void DistillationColumnInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[4] = {
      [COLUMN_IN_A_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [COLUMN_IN_B_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [COLUMN_OUT_A_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [COLUMN_OUT_B_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Distillation Column";
  def.overlayTex = "assets/block/machines/distillery_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 2;
  def.machine.outputSlots = 2;
  def.machine.slotCount = 4;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 7;
  for (int i = COLUMN_TANK_IN_A; i <= COLUMN_TANK_IN_C; i++) {
    def.machine.fluidTanks[i].capacity = COLUMN_TANK_CAPACITY;
    def.machine.fluidTanks[i].input = true;
  }
  for (int i = COLUMN_TANK_OUT_A; i <= COLUMN_TANK_OUT_D; i++) {
    def.machine.fluidTanks[i].capacity = COLUMN_TANK_CAPACITY;
    def.machine.fluidTanks[i].output = true;
  }
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = COLUMN_RECIPE_ID;
  def.machine.tickFn = DistillationColumnTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DistillationColumnInit);
