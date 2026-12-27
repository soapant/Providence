#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(LargeChemicalReactorRecipes, "large_chemical_reactor",
              VOLT_LV) {
  recipe("500 mB Sulfur Dioxide + 250 mB Oxygen + 500 mB Water + ~1 Catalyst "
         "-> 1000 mB Sulfuric Acid | 10s");
  recipe("1000mb Acetylene + 1000mb Hydrochloric Acid + 1000mb Water + "
         "100mb Hydrogen Peroxide -> 1 Damp PVC Resin | 20s");
  recipe("1 Sodium Sulfate Dust + 1 Limestone Dust -> "
         "1 Soda Ash Dust + 1 Tailings Dust + 500 mB Carbon Dioxide | 15s");
}

