#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(MixerRecipes, "mixer", VOLT_ULV) {
  recipe("1 Sodium Hydroxide Dust + 1 Sodium Sulfide Dust + 1000 mB Water -> "
         "1000 mB White Liquor | 10s");
  recipe("2 Salt Dust + 1000 mB Water -> 1000 mB Raw Brine | 10s");
  recipe("1 Quicklime Dust + 250 mB Water -> 1 Slaked Lime Dust | 10s");
  recipe("900 mB Water + 100 mB Oil -> 1000 mB Flotation Water | 8s");
  recipe("4 Resin + 2 Charcoal Dust + 1000 mB Water -> 1 Grease | 20s");
  recipe("500 mB Hydrogen Chloride + 500 mB Water -> "
         "1000 mB Hydrochloric Acid | 5s");
  recipe("1000 mB Spent Brine + 1 Salt Dust -> 1000 mB Raw Brine | 10s");
  recipe("1000 mB Acid Tailings + 1 Slaked Lime Dust -> "
         "1 Gypsum Dust + 1000 mB Water | 10s");
  recipe("1 Cellulose Dust + 1000 mB Water -> 1000 mB Paper Pulp");
  recipe("1000 mB Red Mud + 500 mB Carbon Dioxide + 500 mB Water -> "
         "1 Stone Dust + 500 mB Sodium Carbonate | 10s");
}

RECIPE_MODULE(MixerRecipesLV, "mixer", VOLT_LV) {
  recipe("1000 mB Green Liquor + 1 Slaked Lime Dust -> "
         "1000 mB White Liquor + 1 Lime Mud | 15s");
  recipe("1000 mB Spent Lye + 1000 mB Weak Black Liquor -> "
         "2000 mB Weak Black Liquor | 10s");
  recipe("250 mB Spent Bleach Liquor + 1000 mB Weak Black Liquor -> "
         "1250 mB Weak Black Liquor | 10s");
}

RECIPE_MODULE(MixerRecipesMV, "mixer", VOLT_MV) {
  recipe("1 Chromium Trioxide Oxide Dust + 2 Alumina Dust + 1 Manganese "
         "Dioxide Dust + 100 mB Water -> 2 Chromia Reference Paste | 10s");
}
