#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(AcidPlantRecipes, "acid_plant", VOLT_LV) {
  recipe("500 mB Sulfur Dioxide + 250 mB Oxygen + ~1 Catalyst -> "
         "500 mB Sulfur Trioxide | 10s");
  recipe("500 mB Sulfur Trioxide + 500 mB Water -> "
         "1000 mB Sulfuric Acid | 10s");
}
