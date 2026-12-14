#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ElectrolyzerRecipes, "electrolyzer", VOLT_ULV) {
  recipe("1000 mB purified_brine-> "
         "600 mB sodium_hydroxide_solution + 300 mB chlorine + "
         "300 mB hydrogen");
  recipe("1000 mB brine -> 1000 mB alkali_solution + 1000 mB chlorine + "
         "1000 mB hydrogen");
}
