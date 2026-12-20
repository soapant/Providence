#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(FluidHeaterRecipes, "fluid_heater", VOLT_ULV) {
  recipe("1b Air -> 1b Hot Air");
  recipe("1b Water -> 1b Steam");
}
