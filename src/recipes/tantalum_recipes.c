#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(TantalumBeneficiationRecipes, "crusher", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "2 Raw Tantalite Ore -> 2 Crushed Tantalite + 1 Quartz Dust | 6s");
}

RECIPE_MODULE(TantalumWashingRecipes, "ore_washer", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "2 Crushed Tantalite + 1000 mB Water -> 2 Washed Tantalite "
      "+ 1 Pegmatite Tailings Dust + 250 mB Ore Slurry | 8s");
}

RECIPE_MODULE(TantalumSeparationRecipes, "magnetic_separator", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "4 Washed Tantalite -> 3 Coltan Concentrate Dust "
      "+ 1 Magnetite Dust + 1 Cassiterite Dust | 10s");
}

RECIPE_MODULE(TantalumDigestionRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "2 Coltan Concentrate Dust + 2000 mB Hydrofluoric Acid + 500 mB Sulfuric Acid -> "
      "1000 mB Mixed Ta-Nb Fluoride Liquor + 1000 mB Acidic Waste | 15s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "1000 mB Mixed Ta-Nb Fluoride Liquor + 500 mB MIBK Solvent -> "
      "500 mB Fluorotantalate Liquor + 500 mB Fluoroniobate Liquor | 14s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "500 mB Fluorotantalate Liquor + 2 Potassium Chloride Dust -> "
      "1 Potassium Heptafluorotantalate Dust + 500 mB Spent Acid Liquor | 12s");
}

RECIPE_MODULE(TantalumReductionRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "1 Potassium Heptafluorotantalate Dust + 5 Sodium Dust -> "
      "1 Raw Tantalum Sponge Dust + 2 Potassium Fluoride Dust + 5 Sodium Fluoride Dust | 20s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "1 Raw Tantalum Sponge Dust + 1000 mB Water -> "
      "1 Tantalum Powder Dust + 1000 mB Fluoride Wash Water | 10s");
}

RECIPE_MODULE(TantalumSinteringRecipes, "kiln", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
      "2 Tantalum Powder Dust + 1000 mB Argon -> "
      "2 Tantalum Ingot + 1000 mB Argon | 15s");
}
