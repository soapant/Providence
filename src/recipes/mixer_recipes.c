#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(MixerRecipes, "mixer", VOLT_ULV) {
  recipe("1 Sodium Hydroxide Dust + 1 Sodium Sulfide Dust + 1000 mB water -> "
         "1000 mB white_liquor");
  recipe("2 Salt Dust + 1000 mB water -> 1000 mB raw_brine");
  recipe("1 Quicklime Dust + 250 mB water -> 1 Slaked Lime Dust");
}
