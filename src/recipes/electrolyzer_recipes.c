#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ElectrolyzerRecipes, "electrolyzer", VOLT_ULV) {
  recipe("1000 mB Purified Brine-> "
         "600 mB Sodium Hydroxide Solution + 300 mB Chlorine + "
         "300 mB Hydrogen");
  recipe("1000 mB Brine -> 1000 mB Alkali Solution + 1000 mB Chlorine + "
         "1000 mB Hydrogen");
  recipe("1000 mB Salt Water -> 700 mB Chlorine + 700 mB Hydrogen + "
         "1 Sodium Hydroxide Dust");

  recipe("1b Water -> 2b Hydrogen + 1b Oxygen");
}

RECIPE_MODULE(ElectrolyzerRecipesLV, "electrolyzer", VOLT_LV) {
  recipe("1000 mB Calcium Chloride Solution -> 2 Slaked Lime Dust + "
         "500 mB Chlorine + 500 mB Hydrogen | 10s");
}

RECIPE_MODULE(ElectrolyzerRecipesMV, "electrolyzer", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2000 mB Hydrogen Fluoride -> "
                     "1000 mB Fluorine + 1000 mB Hydrogen | 10s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Sodium Chloride Dust -> 2 Sodium Dust + "
                     "500 mB Chlorine | 10s");
}
