#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(SolidifierRelationRecipes, "solidifier", VOLT_ULV) {
  Recipes_ForEachMaterial(
      MAT_FILTER_ALL, VOLT_ULV,
      "144mB molten_%{@material} + ~1 Ingot Casting Mold -> 1 %{ingot}");
}
