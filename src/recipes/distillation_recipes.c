#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(DistillationRecipes, "distillation_column", VOLT_ULV) {
  recipe("1000 mB Sour Gas -> 400 mB Hydrogen Sulfide + 300 mB Methane + "
         "300 mB Carbon Dioxide");
  recipe("1000 mB Natural Gas -> 300 mB Butane + 300 mB Propane + "
         "400 mB Methane");
  recipe("1000 mB Oil -> 500 mB Vacuum Distillate + 300 mB Gasoline + "
         "200 mB Tar");
  recipe("10000 mB Air -> 7806 mB Nitrogen + 2095 mB Oxygen + "
         "93 mB Argon + 4 mB Carbon Dioxide + 1 mB Neon + 1 mB Helium");
  recipe("1000 mB Reformate -> 250 mB Benzene + 250 mB Toluene + "
         "250 mB Xylene + 250 mB Tar | 10s");
}
