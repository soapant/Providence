#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(EvaporatorRecipes, "evaporator", VOLT_ULV) {
  recipe("500 mB sodium_hydroxide_solution -> 1 Sodium Hydroxide Dust + "
         "250 mB water_vapour");
}
