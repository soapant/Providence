#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"
#include <stdbool.h>
#include <stdint.h>

#define WIREMILL_IN_SLOT 0
#define WIREMILL_OUT_SLOT 1
#define WIREMILL_RECIPE_ID "wiremill"

static void WiremillTick(MachineContext *ctx) {
  Machine_ProcessRecipe(ctx, -1, NULL, 20);
}

static void WiremillSetup(MachineDef *m, VoltageTier tier, void *ud) {
  (void)ud;
  m->energyStorages[0].tier = tier;
  m->energyStorages[0].hasTier = true;
}

static void WiremillInit(void) {
  static bool registered = false;
  if (registered)
    return;
  registered = true;

  static MachineSlot wiremillSlots[] = {
      [WIREMILL_IN_SLOT] = {.role = MACHINE_SLOT_INPUT},
      [WIREMILL_OUT_SLOT] = {.role = MACHINE_SLOT_OUTPUT, .takeOnly = true},
  };
  VoltageTier tiers[VOLT_COUNT];
  for (int t = 0; t < VOLT_COUNT; t++)
    tiers[t] = (VoltageTier)t;

  MachineTierDef def = {0};
  def.baseName = "Wiremill";
  def.overlayTex = "assets/block/machines/wiremill_overlay.png";
  def.tiers = tiers;
  def.tierCount = VOLT_COUNT;
  def.machine.kind = MACHINE_KIND_EU_CONSUMER;
  def.machine.inputSlots = 1;
  def.machine.outputSlots = 1;
  def.machine.slotCount = 2;
  def.machine.slots = wiremillSlots;
  def.machine.energyStorageCount = 1;
  def.machine.energyStorages[0].input = true;
  def.machine.recipeId = WIREMILL_RECIPE_ID;
  def.machine.tickFn = WiremillTick;
  def.setup = WiremillSetup;
  MachineTiers_Register(&def);
}
REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, WiremillInit);
