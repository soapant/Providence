#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define BENDER_IN_SLOT 0
#define BENDER_OUT_SLOT 1
#define BENDER_RECIPE_ID "bender"

static void BenderTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void BenderInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot benderSlots[] = {
      [BENDER_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [BENDER_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  for (int t = 0; t < VOLT_COUNT; t++)
    tiers[t] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Bender";
  def.overlayTex = "assets/block/machines/bender_overlay.png";
  def.tiers = tiers;
  def.tierCount = VOLT_COUNT;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = benderSlots;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = BENDER_RECIPE_ID;
  def.machine.tickFn = BenderTick;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, BenderInit);
