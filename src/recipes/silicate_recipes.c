#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(MagneticSeparationRecipes, "magnetic_separator", VOLT_LV) {
  recipe("1 Washed Sand Dust -> 1 Magnetic Fraction Dust + "
         "1 Nonmagnetic Sand Dust | 10s");
  recipe("1 Magnetic Fraction Dust -> 1 Magnetite Dust + "
         "1 Hematite Dust @60% + 1 Ilmenite Dust @50% + "
         "1 Biotite Dust @40% + 1 Hornblende Dust @30% | 20s");
  recipe("4 Kaolin Concentrate -> 4 Kaolin Dust + "
         "1 Iron Oxide Dust @25% | 10s");
}

RECIPE_MODULE(FlotationRecipes, "flotation_cell", VOLT_LV) {
  recipe("1 Nonmagnetic Sand Dust + 1000 mB Flotation Water + "
         "100 mB Sulfuric Acid + 100 mB Sodium Aromatic Sulfonate -> "
         "1 Mica Dust + 1 Deslimed Sand Dust + 1000 mB Tailings | 20s");
  recipe("1 Deslimed Sand Dust + 1000 mB Flotation Water + "
         "100 mB Sodium Hydroxide Solution -> 1 Pyrite Dust + "
         "1 Garnet Dust @50% + 1 Zircon Dust @40% + 1 Clean Sand Dust + "
         "1000 mB Tailings | 20s");
  recipe("1 Clean Sand Dust + 1000 mB Flotation Water + "
         "100 mB Sulfuric Acid -> 1 Quartz Dust + 1 Mixed Feldspar Dust + "
         "1 Albite Dust @20% + 1 Anorthite Dust @20% + 1000 mB Tailings | 20s");
}
