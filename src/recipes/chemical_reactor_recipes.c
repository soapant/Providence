#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ChemicalReactorRecipes, "chemical_reactor", VOLT_ULV) {
  recipe("6 Washed Pulp Dust + 250 mB bleach_solution -> 6 Bleached Pulp Dust "
         "+ 250 mB spent_bleach_liquor");
  recipe("1 Sodium Hydroxide Dust + 250 mB chlorine + 750 mB water -> "
         "1000 mB bleach_solution");
  recipe("1 Soda Ash Dust + 1 Slaked Lime Dust + 1000 mB raw_brine -> "
         "1 Brine Sludge Dust + 1000 mB purified_brine");
  recipe("1 Slaked Lime Dust + 1000 mB raw_brine -> "
         "2 Brine Sludge Dust + 500 mB purified_brine");
  recipe("1000 mB purified_brine + 250 mB ammonia + 250 mB carbon_dioxide -> "
         "2 Sodium Bicarbonate Dust + 500 mB ammonium_chloride_solution");
  recipe("1 Slaked Lime Dust + 500 mB ammonium_chloride_solution -> "
         "250 mB ammonia + 500 mB calcium_chloride_solution");
}
