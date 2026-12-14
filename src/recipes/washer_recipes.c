#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(WasherRecipes, "washer", VOLT_ULV) {
  recipe("6 Unbleached Pulp Dust + 1000 mB water -> 6 Washed Pulp Dust + "
         "1000 mB weak_black_liquor");
}
