#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ComponentCraftingRecipes, "crafting_table", VOLT_ULV) {
  recipe("1 Oak Log -> 4 Oak Planks");
}

RECIPE_MODULE(SilicatePrecipitationRecipes, "chemical_reactor", VOLT_LV) {
  recipe("1000 mB Pregnant Leach Solution + 1 Slaked Lime Dust -> "
         "1 Iron Hydroxide Dust + 1000 mB Iron Free Solution | 20s");
  recipe("1000 mB Iron Free Solution + 250 mB Sodium Hydroxide Solution -> "
         "1 Aluminium Hydroxide Dust + 1000 mB Aluminium Free Solution | 20s");
  recipe("1000 mB Aluminium Free Solution + 250 mB Sodium Hydroxide Solution "
         "-> 1 Magnesium Hydroxide Dust + 1 Brucite Dust @30% + "
         "1000 mB Final Brine | 20s");
}

RECIPE_MODULE(SilicateCrystallizationRecipes, "chemical_reactor", VOLT_LV) {
  recipe("1000 mB Concentrated Brine -> 1 Potassium Sulfate Dust + "
         "1000 mB Sodium Brine | 20s");
  recipe("1000 mB Sodium Brine -> 1 Sodium Sulfate Dust + "
         "1000 mB Lithium Brine | 20s");
  recipe("1000 mB Lithium Brine + 1 Soda Ash Dust -> 1 Lithium Carbonate Dust "
         "+ 1000 mB Spent Brine | 20s");
}
