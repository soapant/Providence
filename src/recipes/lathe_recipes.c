#include "recipes.h"
#include "module_init.h"
#include "material_data.h"

RECIPE_MODULE(LatheRelationRecipes, "lathe", VOLT_ULV) {
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV, "1 %{bolt} -> 2 %{screw}");
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "1 %{plate} -> 2 %{washer}");
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV,
                          "1 %{plate} + 100 mB Lubricant -> 1 %{lens}");
  recipe("1 Steel Rod -> 2 Cotter Pin");
  Recipes_ForEachVoltage("1 material_rod -> 2 material_pin");
  recipe("1 Cast Iron Ingot -> 1 Tailstock");
  recipe("1 Steel Rod -> 1 Steel Shaft | mode:1");
  recipe("1 Steel Rod -> 1 Steel Leadscrew | mode:2");
  recipe("1 Steel Rod -> 1 Steel Linear Guide | mode:3");
  recipe("1 Cast Iron Ingot -> 1 Cast Iron Headstock | mode:1");
  recipe("1 Steel Ingot -> 1 Steel Lathe Chuck");
  recipe("1 Copper Rod -> 2 Contact Tip | mode:1");
  recipe("1 Copper Rod -> 2 Contact Pin");
  recipe("1 Oak Planks -> 2 Dowel Pin");
}
