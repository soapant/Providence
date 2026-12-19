#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(FluidExtractorRecipes, "fluid_extractor", VOLT_ULV) {
  recipe("1 Glass -> 144mb Molten Glass");
}

RECIPE_MODULE(FluidExtractorRelationRecipes, "fluid_extractor", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "1 %{ingot} -> 144mB molten_%{@material}");
}
