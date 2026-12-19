#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(ScrewCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV, "2 %{bolt} -> 1 %{screw}");
}

RECIPE_MODULE(CoilCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "8 %{wire_1x} + ~1 tool:hammer -> 1 %{coil}");
}

RECIPE_MODULE(CoilAssemblerRecipes, "assembler", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "8 %{wire_1x} -> 1 %{coil} | mode:8");
}

RECIPE_MODULE(WasherCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "1 %{plate} + ~1 tool:hammer -> 2 %{washer}");
}

RECIPE_MODULE(LensCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "1 %{plate} + 1 Sand + ~1 tool:file -> 1 %{lens}");
}
