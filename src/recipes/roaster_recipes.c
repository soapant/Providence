#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(RoasterRecipes, "roaster", VOLT_ULV) {
  recipe("1 Limestone Dust -> 1 Quicklime Dust + 200 mB Carbon Dioxide");
  recipe("4 Sodium Bicarbonate Dust -> 2 Soda Ash Dust + "
         "500 mB Water Vapour + 500 mB Carbon Dioxide");
  recipe("2 Salt Dust + 500 mB Sulfuric Acid -> 1 Sodium Sulfate Dust + "
         "500 mB Hydrogen Chloride");
  recipe("2 Aluminium Hydroxide Dust -> 1 Alumina Dust + "
         "500 mB Water Vapour");
  recipe("1 Sulfur Dust + 500 mB Oxygen -> 500 mB Sulfur Dioxide");
  recipe("4 Carbon Dust -> 1 Graphite Ingot");
  recipe("1 Sodium Sulfide Dust + 1 Limestone Dust -> 1 Soda Ash Dust + "
         "1 Tailings Dust");
  recipe(
                     "2 Feldspar Dust + 3 Calcite Dust -> "
                     "1 Potassium Carbonate Dust + 2 Silica Dust | 20s");
}

RECIPE_MODULE(RoasterRecipesLV, "roaster", VOLT_LV) {
  recipe("1000 mB Black Liquor + 500 mB Oxygen -> 1000 mB Green Liquor + "
         "250 mB Carbon Dioxide + 250 mB Steam | 20s");
}

RECIPE_MODULE(TailingsRoastRecipes, "roaster", VOLT_ULV) {
  recipe("1 Pyrite Dust -> 1 Iron Oxide Dust + 1000 mB Sulfur Dioxide | 10s");
}

RECIPE_MODULE(MvOxideRoasterRecipes, "roaster", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Zinc Dust + 500 mB Air -> 1 Zinc Oxide Dust | 8s");
}

