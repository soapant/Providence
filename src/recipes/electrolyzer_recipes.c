#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ElectrolyzerRecipes, "electrolyzer", VOLT_ULV) {
  recipe("1000 mB Air -> 210 mB Oxygen + 790 mB Nitrogen");
  recipe("1000 mB Purified Brine-> "
         "600 mB Sodium Hydroxide Solution + 300 mB Chlorine + "
         "300 mB Hydrogen");
  recipe("1000 mB Brine -> 1000 mB Alkali Solution + 1000 mB Chlorine + "
         "1000 mB Hydrogen");
  recipe("1000 mB Salt Water -> 500 mB Chlorine + 500 mB Hydrogen + "
         "1 Sodium Hydroxide Dust");
}
