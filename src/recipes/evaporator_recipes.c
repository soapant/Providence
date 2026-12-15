#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(EvaporatorRecipes, "evaporator", VOLT_ULV) {
  recipe("600 mB Sodium Hydroxide Solution -> 2 Sodium Hydroxide Dust + "
         "400 mB Water Vapour");
  recipe("1000 mB Salt Water -> 800 mB Steam + 1 Wet Salt");
}

RECIPE_MODULE(EvaporatorRecipesLV, "evaporator", VOLT_LV) {
  recipe("1000 mB Weak Black Liquor -> 250 mB Black Liquor + "
         "750 mB Water Vapour | 20s");
}
