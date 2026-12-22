#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(FurnaceRelationRecipes, "furnace", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ORE, VOLT_ULV,
                          "3 %{raw_ore} -> 1 %{ingot}");
  recipe("2 Oak Log -> 1 Charcoal Dust");
  recipe("1 Steel Dust -> 1 Steel Ingot");
  recipe("1 Cast Iron Dust -> 1 Cast Iron Ingot");
  recipe("1 Solder Dust -> 1 Solder Ingot");
  recipe("1 Graphite Dust -> 1 Graphite Ingot");
  recipe("1 Silicon Dust -> 1 Silicon Ingot");
}
