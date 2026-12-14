#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(EvaporatorRecipes, "evaporator", VOLT_ULV) {
  recipe("600 mB sodium_hydroxide_solution -> 2 Sodium Hydroxide Dust + "
         "400 mB water_vapour");
}
