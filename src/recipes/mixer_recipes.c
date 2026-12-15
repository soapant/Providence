#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(MixerRecipes, "mixer", VOLT_ULV) {
    recipe("1 Sodium Hydroxide Dust + 1 Sodium Sulfide Dust + 1000 mB Water -> 1000 mB White Liquor | 10s");
    recipe("2 Salt Dust + 1000 mB Water -> 1000 mB Raw Brine | 5s");
    recipe("1 Quicklime Dust + 250 mB Water -> 1 Slaked Lime Dust | 10s");
    recipe("900 mB Water + 100 mB Oil -> 1000 mB Flotation Water | 5s");
    recipe("500 mB Sulfur Trioxide + 500 mB Water -> 1000 mB Sulfuric Acid | 10s");
    recipe("4 Resin + 2 Charcoal Dust + 1000 mB Water -> 1 Grease | 20s");
}
