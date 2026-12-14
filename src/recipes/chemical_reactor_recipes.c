#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ChemicalReactorRecipes, "chemical_reactor", VOLT_ULV) {
  recipe("6 Washed Pulp Dust + 250 mB bleach_solution -> 6 Bleached Pulp Dust "
         "+ 250 mB spent_bleach_liquor");
}
