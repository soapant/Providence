#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(DryerRecipes, "dryer", VOLT_ULV) {
  recipe("6 Damp Cellulose Dust + 500 mB Hot Air -> 6 Cellulose Dust + "
         "250 mB Water Vapour");
  recipe("1 Wet Salt -> 2 Salt Dust");
  recipe("1 Damp Paper + 500 mB Hot Air -> 1 Paper + 250 mB Water Vapour");
  recipe("2 Kaolin Concentrate + 500 mB Hot Air -> 2 Kaolin Dust + "
         "250 mB Water Vapour");
}
