#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(ScrewCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV, "2 %{bolt} -> 1 %{screw}");
}

RECIPE_MODULE(CoilCraftingRecipes, "crafting_table", VOLT_ULV) {
  MATERIALS_FOR_EACH(mat) {
    char coil[128], wire1x[192];
    Material_FormName(coil, sizeof(coil), "coil", mat->name);
    snprintf(wire1x, sizeof(wire1x), "%s 1x Wire", mat->displayName);
    // Recipe_AddTieredAt(VOLT_ULV, "8 %s -> 1 %s", wire1x, coil);
  }
}

RECIPE_MODULE(CoilAssemblerRecipes, "assembler", VOLT_ULV) {
  MATERIALS_FOR_EACH(mat) {
    char coil[128], wire1x[192];
    Material_FormName(coil, sizeof(coil), "coil", mat->name);
    snprintf(wire1x, sizeof(wire1x), "%s 1x Wire", mat->displayName);
    // Recipe_AddTieredAt(VOLT_ULV, "8 %s -> 1 %s", wire1x, coil);
  }
}

RECIPE_MODULE(WasherCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "2 %{plate} -> 1 %{washer}");
}

RECIPE_MODULE(LensCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV, "6 %{plate} -> 1 %{lens}");
}
