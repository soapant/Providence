#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ElectrolyzerRecipes, "electrolyzer", VOLT_ULV) {
  recipe("1000 mB brine -> 500 mB sodium_hydroxide_solution + 250 mB chlorine "
         "+ 250 mB hydrogen");
}
