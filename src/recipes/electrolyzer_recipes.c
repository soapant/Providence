#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ElectrolyzerRecipes, "electrolyzer", VOLT_ULV) {
  recipe("1000 mB Purified Brine-> "
         "600 mB Sodium Hydroxide Solution + 300 mB Chlorine + "
         "300 mB Hydrogen");
  recipe("1000 mB Brine -> 1000 mB Alkali Solution + 1000 mB Chlorine + "
         "1000 mB Hydrogen");
}
