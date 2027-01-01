#include "machines.h"
#include "machine_tiers.h"
#include "module_init.h"
#include "energy_tier.h"

#define DYE_VAT_RECIPE_ID "dye_vat"

static MachineSlot dyeVatSlots[] = {
    MACHINE_SLOT_IN,  MACHINE_SLOT_IN,  MACHINE_SLOT_IN,
    MACHINE_SLOT_OUT, MACHINE_SLOT_END,
};

static void DyeVatInit(void) {
  static SimpleMachineDef def = {
      .baseName = "Dye Vat",
      .overlayTex = "assets/block/machines/dye_vat_overlay.png",
      .casingBlock = "ULV Machine Casing",
      .recipeId = DYE_VAT_RECIPE_ID,
      .minTier = VOLT_ULV,
      .slots = dyeVatSlots,
      .defaultTime = 100,
      .multiblockCasing = "Chemical Casing",
      .perfectOverclock = true,
  };
  Machine_RegisterSimple(&def);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, DyeVatInit);
