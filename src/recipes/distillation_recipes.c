#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(DistillationRecipes, "distillation_column", VOLT_ULV) {
  recipe("1000 mB Natural Gas -> 300 mB Butane + 300 mB Propane + "
         "400 mB Methane");
}
