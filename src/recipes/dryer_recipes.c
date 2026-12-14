#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(DryerRecipes, "dryer", VOLT_ULV) {
  recipe("6 Damp Cellulose Dust + 500 mB hot_air -> 6 Cellulose Dust + "
         "250 mB water_vapour");
}
