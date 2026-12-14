#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(LatheRelationRecipes, "lathe", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++)
    recipe_tier(t, "1 material_rod -> 2 material_pin");
  recipe("1 Cast Iron Ingot -> 1 Tailstock");
  recipe("1 Steel Rod -> 1 Steel Shaft");
  recipe("1 Steel Rod -> 1 Steel Leadscrew");
  recipe("1 Steel Rod -> 1 Steel Linear Guide");
  recipe("1 Cast Iron Ingot -> 1 Cast Iron Headstock");
  recipe("1 Steel Ingot -> 1 Steel Lathe Chuck");
  recipe("1 Copper Rod -> 2 Contact Tip");
  recipe("1 Copper Rod -> 2 Contact Pin");
  recipe("1 Oak Planks -> 2 Dowel Pin");
}
