#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(KilnRecipes, "kiln", VOLT_ULV) {
  recipe("1 Unfired Ceramic Tile -> 1 Ceramic Tiles | 10s");
  recipe("1 Unfired Ceramic Tube -> 1 Ceramic Tube | 10s");
  recipe("2 Kaolin Dust + 1 Silica Dust + 1 Alumina Dust -> 1 Ceramic Fibre "
         "Insulation | 15s");
  recipe("1 Sand + 1 Soda Ash Dust + 1 Limestone Dust -> 1 Glass | 10s");
  recipe("6 Resin + 3 Charcoal Dust -> 1 Rubber | 20s");
}

RECIPE_MODULE(KilnRecipesLV, "kiln", VOLT_LV) {
  recipe("1 Lime Mud -> 1 Quicklime Dust + 250 mB Carbon Dioxide | 15s");
  recipe("1 Iron Hydroxide Dust -> 1 Hematite Dust + 500 mB Steam | 10s");
  recipe("1 Aluminium Hydroxide Dust -> 1 Alumina Dust + 500 mB Steam | 10s");
  recipe("1 Magnesium Hydroxide Dust -> 1 Magnesia Dust + 500 mB Steam | 10s");
  recipe("1 Brucite Dust -> 1 Magnesia Dust + 500 mB Steam | 10s");
  recipe("1 Calcite Dust -> 1 Quicklime Dust + 1000 mB Carbon Dioxide | 10s");
  recipe("1 Jarosite Dust -> 1 Hematite Dust + 1000 mB Sulfur Dioxide | 10s");
}

RECIPE_MODULE(ChromiumAluminothermicRecipes, "kiln", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV,VOLT_MV,"1 Chromium Trioxide Oxide Dust + 2 Alumina Dust -> "
         "2 Chromium Ingot| 20s");

  recipe_tier_scoped(VOLT_LV,VOLT_MV,"1 Chromite Dust + 1 Soda Ash Dust + 1 Slaked Lime Dust + 1500 mB Oxygen -> "
         "1 Roasted Chromite Dust + 1000 mB Carbon Dioxide | 15s");
}
