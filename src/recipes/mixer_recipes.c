#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(MixerRecipes, "mixer", VOLT_ULV) {
  recipe("1 Sodium Hydroxide Dust + 1 Sodium Sulfide Dust + 1000 mB Water -> "
         "1000 mB White Liquor");
  recipe("2 Salt Dust + 1000 mB Water -> 1000 mB Raw Brine");
  recipe("1 Quicklime Dust + 250 mB Water -> 1 Slaked Lime Dust");
  recipe("900 mB Water + 100 mB Oil -> 1000 mB Flotation Water");
  recipe("500 mB Sulfur Trioxide + 500 mB Water -> 1000 mB Sulfuric Acid");
}
