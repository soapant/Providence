#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include <stdio.h>

static int MaterialTierOf(const MaterialData *mat) {
  int tier = Material_VoltageTierIndex(mat);
  if (tier < 0) {
    const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
    tier = td != NULL ? (int)td->tier : 0;
  }
  return tier;
}

static void CraftScrewMaterial(const MaterialData *mat) {
  char bolt[128], screw[128], buf[512];
  Material_FormName(bolt, sizeof(bolt), "bolt", mat->name);
  Material_FormName(screw, sizeof(screw), "screw", mat->name);
  snprintf(buf, sizeof(buf), "4 %s -> 1 %s", bolt, screw);
  int tier = MaterialTierOf(mat);
  recipe_tier_scoped((VoltageTier)tier, (VoltageTier)tier, buf);
}

static void CoilMaterial(const MaterialData *mat) {
  char coil[128], wire1x[192], buf[512];
  Material_FormName(coil, sizeof(coil), "coil", mat->name);
  snprintf(wire1x, sizeof(wire1x), "%s 1x Wire", mat->displayName);
  snprintf(buf, sizeof(buf), "8 %s -> 1 %s", wire1x, coil);
  int tier = MaterialTierOf(mat);
  recipe_tier_scoped((VoltageTier)tier, (VoltageTier)tier, buf);
}

RECIPE_MODULE(ScrewCraftingRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(CraftScrewMaterial);
}

RECIPE_MODULE(CoilCraftingRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(CoilMaterial);
}

RECIPE_MODULE(CoilAssemblerRecipes, "assembler", VOLT_ULV) {
  MaterialData_ForEachMaterial(CoilMaterial);
}

static void CraftWasherMaterial(const MaterialData *mat) {
  char plate[128], washer[128], buf[512];
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(washer, sizeof(washer), "washer", mat->name);
  snprintf(buf, sizeof(buf), "2 %s -> 1 %s", plate, washer);
  int tier = MaterialTierOf(mat);
  recipe_tier_scoped((VoltageTier)tier, (VoltageTier)tier, buf);
}

RECIPE_MODULE(WasherCraftingRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(CraftWasherMaterial);
}
