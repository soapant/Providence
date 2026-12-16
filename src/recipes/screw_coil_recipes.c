#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

static void CraftScrewMaterial(const MaterialData *mat) {
  char bolt[128], screw[128];
  Material_FormName(bolt, sizeof(bolt), "bolt", mat->name);
  Material_FormName(screw, sizeof(screw), "screw", mat->name);
  Recipe_AddTieredAt(VOLT_ULV, "2 %s -> 1 %s", bolt, screw);
}

static void CoilMaterial(const MaterialData *mat) {
  char coil[128], wire1x[192];
  Material_FormName(coil, sizeof(coil), "coil", mat->name);
  snprintf(wire1x, sizeof(wire1x), "%s 1x Wire", mat->displayName);
  // Recipe_AddTieredAt(VOLT_ULV, "8 %s -> 1 %s", wire1x, coil);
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
  char plate[128], washer[128];
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(washer, sizeof(washer), "washer", mat->name);
  Recipe_AddTieredAt(VOLT_ULV, "2 %s -> 1 %s", plate, washer);
}

RECIPE_MODULE(WasherCraftingRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(CraftWasherMaterial);
}

static void CraftLensMaterial(const MaterialData *mat) {
  char plate[128], lens[128];
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(lens, sizeof(lens), "lens", mat->name);
  Recipe_AddTieredAt(VOLT_ULV, "6 %s -> 1 %s", plate, lens);
}

RECIPE_MODULE(LensCraftingRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(CraftLensMaterial);
}
