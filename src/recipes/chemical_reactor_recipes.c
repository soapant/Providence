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
  recipe("1000 mB butane -> 800 mB 1_3_butadiene + 400 mB hydrogen");
  recipe("1000 mB methane -> 600 mB ethylene + 400 mB hydrogen");
  recipe("1 Coal Dust + 2000 mB hydrogen -> 250 mB benzene + "
         "500 mB methane");
  recipe("750 mB benzene + 250 mB ethylene -> 1000 mB styrene + "
         "250 mB hydrogen");
  recipe("250 mB styrene + 750 mB 1_3_butadiene + 1000 mB water + "
         "1 Salt Dust + 1 Sodium Hydroxide Dust -> "
         "2000 mB styrene_butadiene_rubber");
  recipe("1000 mB 1_3_butadiene + 1000 mB water + 1 Salt Dust + "
         "1 Sodium Hydroxide Dust -> 2000 mB polybutadiene_rubber");
  recipe("1000 mB carbon_monoxide + 1 Sodium Hydroxide Dust -> "
         "1000 mB formic_acid");
  recipe("1000 mB styrene_butadiene_rubber + 100 mB formic_acid -> "
         "1 Rubber + 900 mB water");
  recipe("1000 mB polybutadiene_rubber + 100 mB formic_acid -> "
         "1 Rubber + 900 mB water");
  recipe("1000 mB hydrogen + 1000 mB chlorine -> 1000 mB hydrochloric_acid");
  recipe("1000 mB purified_brine + 1000 mB ammonia + 1000 mB carbon_dioxide "
         "-> 1000 mB sodium_carbonate + 1000 mB ammonium_chloride");
  recipe("1000 mB methane + 1000 mB ammonia + 1000 mB oxygen -> "
         "1000 mB cyanide_solution");
}

RECIPE_MODULE(ChemicalReactorRecipesIV, "chemical_reactor", VOLT_IV) {
  recipe("1000 mB sodium_aluminate_solution + 1000 mB carbon_dioxide -> "
         "2 Aluminium Hydroxide Dust + 1000 mB sodium_carbonate");
  recipe("1000 mB sodium_carbonate + 2 Aluminium Hydroxide Dust + "
         "1000 mB hydrogen_fluoride -> 1000 mB cryolite + 1000 mB water");
}

RECIPE_MODULE(ChemicalReactorRecipesHV, "chemical_reactor", VOLT_HV) {
  recipe("2 Concentrated Fluorite + 1000 mB sulfuric_acid -> "
         "1000 mB hydrogen_fluoride + 1000 mB acid_tailings");
}
