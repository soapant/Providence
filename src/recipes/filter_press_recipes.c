#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(FilterPressRecipes, "filter_press", VOLT_ULV) {
  recipe("6 Bleached Pulp Dust -> 6 Damp Cellulose Dust + 250 mB Water");
  recipe("1000 mB Raffinate -> 750 mB Dewaxed Oil");
  recipe("1000 mB Tailings -> 2 Tailings Dust + 750 mB Water | 10s");
}

RECIPE_MODULE(FilterPressRecipesLV, "filter_press", VOLT_LV) {
  recipe("1000 mB Paper Pulp -> 1 Damp Paper + 500 mB Water");
}
