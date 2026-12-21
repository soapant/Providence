#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(WasherRecipes, "washer", VOLT_ULV) {
  recipe("6 Unbleached Pulp Dust + 1000 mB Water -> 6 Washed Pulp Dust + "
         "1000 mB Weak Black Liquor");
}

RECIPE_MODULE(SilicateDeslimeRecipes, "washer", VOLT_LV) {
  recipe("1 Liberated Sand Dust + 1000 mB Water -> 1 Washed Sand Dust + "
         "1000 mB Tailings | 10s");
}

RECIPE_MODULE(TailingsSandRecipes, "washer", VOLT_ULV) {
  recipe("1 Tailings Dust + 1000 mB Water -> 1 Sand + 1000 mB Tailings | 10s");
}
