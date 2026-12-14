#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ElectrolyzerRecipes, "electrolyzer", VOLT_ULV) {
  recipe("1000 mB purified_brine + 500 mB water -> "
         "600 mB sodium_hydroxide_solution + 300 mB chlorine + "
         "300 mB hydrogen");
}
