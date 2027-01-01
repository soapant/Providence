#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(HydrogenPeroxideChemicalReactorRecipes, "chemical_reactor",
              VOLT_ULV) {
  recipe("1000 mB Xylene + 3000 mB Oxygen + ~1 Catalyst -> "
         "1000 mB Phthalic Anhydride + 3000 mB Water | 15s");
  recipe("1000 mB Phthalic Anhydride + 750 mB Benzene + ~1 Catalyst -> "
         "1000 mB Benzoylbenzoic Acid | 15s");
  recipe("1000 mB Benzoylbenzoic Acid + 250 mB Sulfuric Acid -> "
         "1000 mB Anthraquinone + 250 mB Water | 10s");
  recipe("1000 mB Anthraquinone + 1000 mB Hydrogen + ~1 Catalyst -> "
         "1000 mB Anthrahydroquinone | 10s");
  recipe("1000 mB Anthrahydroquinone + 1000 mB Oxygen -> "
         "1000 mB Anthraquinone + 500 mB Hydrogen Peroxide | 10s");
}

RECIPE_MODULE(HydrogenPeroxideLcrRecipes, "large_chemical_reactor", VOLT_LV) {
  recipe("1000 mB Anthraquinone + 1000 mB Hydrogen + 1000 mB Oxygen + "
         "~1 Catalyst -> 500 mB Hydrogen Peroxide + 1000 mB Anthraquinone | "
         "10s");
}
