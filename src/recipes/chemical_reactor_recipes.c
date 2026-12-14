#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ChemicalReactorRecipes, "chemical_reactor", VOLT_ULV) {
  recipe("6 Washed Pulp Dust + 250 mB bleach_solution -> 6 Bleached Pulp Dust "
         "+ 250 mB spent_bleach_liquor");
  recipe("1 Sodium Hydroxide Dust + 250 mB chlorine + 750 mB water -> "
         "1000 mB bleach_solution");
  recipe("1 Soda Ash Dust + 1 Slaked Lime Dust + 1000 mB raw_brine -> "
         "1 Brine Sludge Dust + 1000 mB purified_brine");
}
