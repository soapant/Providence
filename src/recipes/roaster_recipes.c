#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(RoasterRecipes, "roaster", VOLT_ULV) {
  recipe("1 Limestone Dust -> 1 Quicklime Dust + 200 mB carbon_dioxide");
  recipe("2 Sodium Bicarbonate Dust -> 1 Soda Ash Dust + "
         "250 mB water_vapour + 250 mB carbon_dioxide");
  recipe("2 Salt Dust + 500 mB sulfuric_acid -> 1 Sodium Sulfate Dust + "
         "500 mB hydrogen_chloride");
}
