#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(WasherRecipes, "washer", VOLT_ULV) {
  recipe("6 Unbleached Pulp Dust + 1000 mB Water -> 6 Washed Pulp Dust + "
         "1000 mB Weak Black Liquor");
  recipe("2 Feldspar Dust + 1000 mB Water -> 1 Kaolin Dust + "
         "1 Potash Dust + 2 Silica Dust | 10s");
  recipe("2 Raw Kaolin + 1000 mB Water -> 2 Kaolin Concentrate + "
         "1 Silica Dust + 1 Feldspar Dust + 500 mB Tailings | 10s");
  recipe("2 Kaolin Concentrate + 1000 mB Water -> 2 Kaolin Dust + "
         "1 Iron Oxide Dust @25% + 500 mB Tailings | 10s");
}

RECIPE_MODULE(SilicateDeslimeRecipes, "washer", VOLT_LV) {
  recipe("1 Liberated Sand Dust + 1000 mB Water -> 1 Washed Sand Dust + "
         "1000 mB Tailings | 10s");
}

RECIPE_MODULE(TailingsSandRecipes, "washer", VOLT_ULV) {
  recipe("2 Tailings Dust + 1000 mB Water -> 2 Sand + 500mB Tailings | 10s");
}
