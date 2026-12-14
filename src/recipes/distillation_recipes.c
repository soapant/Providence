#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(DistillationRecipes, "distillation_column", VOLT_ULV) {
  recipe("1000 mB Natural Gas -> 300 mB Butane + 300 mB Propane + "
         "400 mB Methane");
  recipe("1000 mB Oil -> 500 mB Vacuum Distillate + 300 mB Gasoline + "
         "200 mB Tar");
  recipe("1000 mB Air -> 210 mB Oxygen + 790 mB Nitrogen");
}
