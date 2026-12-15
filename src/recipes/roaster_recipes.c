#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(RoasterRecipes, "roaster", VOLT_ULV) {
  recipe("1 Limestone Dust -> 1 Quicklime Dust + 200 mB Carbon Dioxide");
  recipe("2 Sodium Bicarbonate Dust -> 1 Soda Ash Dust + "
         "250 mB Water Vapour + 250 mB Carbon Dioxide");
  recipe("2 Salt Dust + 500 mB Sulfuric Acid -> 1 Sodium Sulfate Dust + "
         "500 mB Hydrogen Chloride");
  recipe("2 Aluminium Hydroxide Dust -> 1 Alumina Dust + "
         "500 mB Water Vapour");
  recipe("1 Sulfur Dust + 500 mB Oxygen -> 500 mB Sulfur Dioxide");
  recipe("4 Carbon Dust -> 1 Graphite Ingot");
}

RECIPE_MODULE(RoasterRecipesMV, "roaster", VOLT_MV) {
  recipe("1000 mB Black Liquor + 500 mB Oxygen -> 1000 mB Green Liquor + "
         "250 mB Carbon Dioxide + 250 mB Steam | 20s");
}
