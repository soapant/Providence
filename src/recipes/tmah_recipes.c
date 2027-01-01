#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(TmahChainRecipes, "large_chemical_reactor", VOLT_LV) {
  recipe("2000 mB Methane + 1000 mB Oxygen -> 1000 mB Acetylene + "
         "1000 mB Hydrogen + 2000 mB Water | 5s");
  recipe(
      "1000 mB Carbon Monoxide + 2000 mB Hydrogen -> 1000 mB Methanol | 10s");
  recipe("1000 mB Ammonia + 1000 mB Methanol -> 1000 mB Methylamine + "
         "1000 mB Water | 5s");
  recipe("1000 mB Methylamine + 1000 mB Methanol -> 1000 mB Dimethylamine + "
         "1000 mB Water | 5s");
  recipe("1000 mB Dimethylamine + 1000 mB Methanol -> 1000 mB Trimethylamine + "
         "1000 mB Water | 5s");
  recipe("1000 mB Methanol + 1000 mB Hydrochloric Acid -> "
         "1000 mB Chloromethane + 1000 mB Water | 5s");
  recipe("1000 mB Trimethylamine + 1000 mB Chloromethane -> "
         "1000 mB tetramethylammonium_chloride | 10s");
  recipe("2000 mB tetramethylammonium_chloride + 2000 mB Water -> "
         "2000 mB tetramethylammonium_hydroxide + 1000 mB Hydrogen + "
         "1000 mB Chlorine | 20s");
}
