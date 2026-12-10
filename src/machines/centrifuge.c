#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define CENT_IN_SLOT 0
#define CENT_OUT_SLOT 1
#define CENT_OUTPUT_COUNT 6
#define CENT_TANK_IN 0
#define CENT_TANK_OUT 1
#define CENT_RECIPE_ID "centrifuge"
#define CENT_TANK_CAPACITY 4000u

static void CentrifugeTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 40);
}

static void CentrifugeInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot slots[1 + CENT_OUTPUT_COUNT] = {
      [CENT_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [CENT_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 1] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 2] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 3] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 4] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
      [CENT_OUT_SLOT + 5] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  int tierCount = 0;
  for (int t = VOLT_MV; t < VOLT_COUNT; t++)
    tiers[tierCount++] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Centrifuge";
  def.overlayTex = "assets/block/machines/centrifuge_overlay.png";
  def.tiers = tiers;
  def.tierCount = tierCount;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = CENT_OUTPUT_COUNT;
  def.machine.slotCount = 1 + CENT_OUTPUT_COUNT;
  def.machine.slots = slots;
  def.machine.fluidTankCount = 2;
  def.machine.fluidTanks[CENT_TANK_IN].capacity = CENT_TANK_CAPACITY;
  def.machine.fluidTanks[CENT_TANK_IN].input = true;
  def.machine.fluidTanks[CENT_TANK_OUT].capacity = CENT_TANK_CAPACITY;
  def.machine.fluidTanks[CENT_TANK_OUT].output = true;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = CENT_RECIPE_ID;
  def.machine.tickFn = CentrifugeTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, CentrifugeInit);
