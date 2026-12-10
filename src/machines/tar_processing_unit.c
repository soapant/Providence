#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define TAR_IN_SLOT 0
#define TAR_OUT_SLOT 1
#define TAR_TANK_IN_A 0
#define TAR_TANK_IN_B 1
#define TAR_TANK_OUT_A 2
#define TAR_TANK_OUT_B 3
#define TAR_TANK_OUT_C 4
#define TAR_TANK_OUT_D 5
#define TAR_RECIPE_ID "tar_processing_unit"
#define TAR_TANK_CAPACITY 4000u

static void TarProcessingTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 100);
}

static void TarProcessingInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[2] = {
      [TAR_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [TAR_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Tar Processing Unit";
  def.overlayTex = "assets/block/machines/chemical_bath_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 6;
  for (int i = TAR_TANK_IN_A; i <= TAR_TANK_IN_B; i++) {
    def.machine.fluidTanks[i].capacity = TAR_TANK_CAPACITY;
    def.machine.fluidTanks[i].input = true;
  }
  for (int i = TAR_TANK_OUT_A; i <= TAR_TANK_OUT_D; i++) {
    def.machine.fluidTanks[i].capacity = TAR_TANK_CAPACITY;
    def.machine.fluidTanks[i].output = true;
  }
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = TAR_RECIPE_ID;
  def.machine.tickFn = TarProcessingTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, TarProcessingInit);
