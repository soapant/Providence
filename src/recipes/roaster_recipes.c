#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(RoasterRecipes, "roaster", VOLT_ULV) {
  recipe("1 Limestone Dust -> 1 Quicklime Dust + 200 mB Carbon Dioxide");
  recipe("2 Sodium Bicarbonate Dust -> 1 Soda Ash Dust + "
         "250 mB Water Vapour + 250 mB Carbon Dioxide");
  recipe("2 Salt Dust + 500 mB Sulfuric Acid -> 1 Sodium Sulfate Dust + "
         "500 mB Hydrogen Chloride");
  recipe("1 Sodium Sulfate Dust + 2 Coal Dust -> 1 Sodium Sulfide Dust + "
         "500 mB Carbon Dioxide");
  recipe("1 Magnesium Dust + 500 mB Oxygen -> 1 Magnesium Oxide Dust");
}
