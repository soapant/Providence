#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(PhotoresistChemicalReactorRecipes, "chemical_reactor", VOLT_ULV) {
  recipe("500 mB Sulfur Trioxide + 500 mB Hydrochloric Acid -> "
         "1000 mB Chlorosulfonic Acid | 10s");
  recipe("1000 mB Aromatic Extract + 1000 mB Chlorosulfonic Acid -> "
         "1000 mB Aromatic Sulfonyl Chloride + 500 mB Hydrochloric Acid | 15s");
  recipe("1000 mB Ammonia + 1250 mB Oxygen + ~1 Catalyst -> "
         "1000 mB Nitrogen Monoxide + 1500 mB Water | 10s");
  recipe(
      "1000 mB Aromatic Sulfonyl Chloride + 1000 mB Sodium Nitrite Solution + "
      "1000 mB Hydrochloric Acid -> 1000 mB Diazonaphthoquinone + "
      "1000 mB Water + 1 Salt Dust | 15s");
  recipe("1000 mB Aromatic Extract + 500 mB Sulfuric Acid -> "
         "1000 mB Aromatic Sulfonic Acid + 250 mB Water | 15s");
  recipe("1000 mB Aromatic Sulfonic Acid + 1 Soda Ash Dust -> "
         "1000 mB Sodium Aromatic Sulfonate + 250 mB Carbon Dioxide | 10s");
}

RECIPE_MODULE(AdvancedCircuitChemicalRecipes, "chemical_reactor", VOLT_LV) {
  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Circuit Board + 100 mB Photoresist + "
                     "500 mB ferric_chloride -> 2 Advanced Circuit Board + "
                     "500 mB acid_tailings | 10s");
}

RECIPE_MODULE(PhotoresistMixerRecipes, "mixer", VOLT_ULV) {
  recipe(
      "1000 mB Nitrogen Monoxide + 500 mB Oxygen + 2 Sodium Hydroxide Dust -> "
      "2000 mB Sodium Nitrite Solution | 10s");
  recipe("750 mB Sodium Aromatic Sulfonate + 250 mB Diazonaphthoquinone + "
         "250 mB Benzene -> 1000 mB Photoresist | 10s");
}

RECIPE_MODULE(PhotoresistLcrRecipes, "large_chemical_reactor", VOLT_LV) {
  recipe("1000 mB Aromatic Sulfonic Acid + 1 Soda Ash Dust + "
         "250 mB Diazonaphthoquinone + 250 mB Benzene -> "
         "1000 mB Photoresist + 250 mB Carbon Dioxide | 15s");
}

RECIPE_MODULE(SiliconLithographyRecipes, "lithography_machine", VOLT_LV) {
  recipe("1 Silicon Wafer + 100 mB Photoresist -> "
         "1 Patterned Silicon Wafer | 5s");
}
