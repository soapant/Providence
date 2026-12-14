#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(DistillationRecipes, "distillation_column", VOLT_ULV) {
  recipe("1000 mB natural_gas -> 300 mB butane + 300 mB propane + "
         "400 mB methane");
}
