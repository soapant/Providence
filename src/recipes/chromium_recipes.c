#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ChromiumBeneficiationRecipes, "crusher", VOLT_MV) {
  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "2 Raw Chromite Ore -> 2 Crushed Chromite + 1 Silica Dust | 6s");
}

RECIPE_MODULE(ChromiumWashingRecipes, "ore_washer", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Crushed Chromite + 1000 mB Water -> 2 Washed Chromite "
                     "+ 1 Tailings Dust + 250 mB Ore Slurry | 8s");
}

RECIPE_MODULE(ChromiumSeparationRecipes, "magnetic_separator", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "4 Washed Chromite -> 3 Purified Chromite "
                     "+ 1 Magnetite Dust + 1 Tailings Dust | 10s");
}

RECIPE_MODULE(ChromiumAcidLeachPrepRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "4 Purified Chromite + 500 mB Sulfuric Acid -> 4 Chromite "
                     "Concentrate Dust "
                     "+ 250 mB Acid Tailings | 12s");
}

RECIPE_MODULE(ChromiumMillingRecipes, "crusher", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Chromite Concentrate Dust -> 2 Chromite Dust + 1 "
                     "Chromite Sand Dust | 8s");
}

RECIPE_MODULE(ChromiumRoastLeachRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1 Roasted Chromite Dust + 1000 mB Water -> "
      "1000 mB Sodium Chromate Solution + 1 Tailings Dust | 10s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1000 mB Sodium Chromate Solution + 500 mB Sulfuric Acid -> "
      "1000 mB Sodium Dichromate Solution + 1 Sodium Sulfate Dust | 10s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1000 mB Sodium Dichromate Solution + 3 Carbon Dust + 1000 mB Water -> "
      "2 Chromium Hydroxide Dust + 1 Soda Ash Dust + 1000 mB Carbon Dioxide | "
      "15s");
}

RECIPE_MODULE(ChromiumCalcinationRecipes, "roaster", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Chromium Hydroxide Dust -> 1 Chromium Trioxide Oxide "
                     "Dust + 3000 mB Steam | 10s");
}

RECIPE_MODULE(ChromiumAluminothermicRecipes, "kiln", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Chromium Trioxide Oxide Dust + 2 Alumina Dust -> "
                     "2 Chromium Ingot| 20s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1 Chromite Dust + 1 Soda Ash Dust + 1 Slaked Lime Dust -> "
      "1 Roasted Chromite Dust + 1000 mB Carbon Dioxide | 15s");
}
