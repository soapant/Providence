#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(LargeChemicalReactorRecipes, "large_chemical_reactor",
              VOLT_LV) {
  recipe("500 mB Sulfur Dioxide + 250 mB Oxygen + 500 mB Water + ~1 Catalyst "
         "-> 1000 mB Sulfuric Acid | 10s");
  recipe("1000 mB Anthraquinone + 1000 mB Hydrogen + 1000 mB Oxygen + "
         "~1 Catalyst -> 500 mB Hydrogen Peroxide + 1000 mB Anthraquinone | "
         "10s");
  recipe("1000 mB Aromatic Sulfonic Acid + 1 Soda Ash Dust + "
         "250 mB Diazonaphthoquinone + 250 mB Benzene -> "
         "1000 mB Photoresist + 250 mB Carbon Dioxide | 15s");
  recipe("1000mb Acetylene + 1000mb Hydrochloric Acid + 1000mb Water + "
         "100mb Hydrogen Peroxide -> 1 Damp PVC Resin | 20s");
  recipe("1 Sodium Sulfate Dust + 1 Limestone Dust -> "
         "1 Soda Ash Dust + 1 Tailings Dust + 500 mB Carbon Dioxide | 15s");
}

RECIPE_MODULE(LargeChemicalReactorScienceRecipes, "large_chemical_reactor",
              VOLT_LV) {
  recipe("2000 mB Methane + 1000 mB Oxygen -> 1000 mB Acetylene + "
         "1000 mB Hydrogen + 2000 mB Water | 5s");
  recipe("1000 mB Carbon Monoxide + 2000 mB Hydrogen -> 1000 mB Methanol | 10s");
  recipe("1000 mB Ammonia + 1000 mB Methanol -> 1000 mB Methylamine + "
         "1000 mB Water | 5s");
  recipe("1000 mB Methylamine + 1000 mB Methanol -> 1000 mB Dimethylamine + "
         "1000 mB Water | 5s");
  recipe("1000 mB Dimethylamine + 1000 mB Methanol -> 1000 mB Trimethylamine + "
         "1000 mB Water | 5s");
  recipe("1000 mB Methanol + 1000 mB Hydrochloric Acid -> "
         "1000 mB Chloromethane + 1000 mB Water | 5s");
  recipe("1000 mB Trimethylamine + 1000 mB Chloromethane -> "
         "1000 mB tetramethylammonium_chloride | 10s");
  recipe("2000 mB tetramethylammonium_chloride + 2000 mB Water -> "
         "2000 mB tetramethylammonium_hydroxide + 1000 mB Hydrogen + "
         "1000 mB Chlorine | 20s");
  recipe("1000 mB Methanol + 500 mB Oxygen -> 1000 mB Formaldehyde + "
         "1000 mB Water | 10s");
  recipe("1000 mB Acetylene + 2000 mB Formaldehyde + ~1 Copper Dust -> "
         "1000 mB butynediol | 10s");
  recipe("1000 mB butynediol + 3000 mB Hydrogen -> 1000 mB 1_4_butanediol | "
         "10s");
  recipe("1000 mB 1_4_butanediol -> 1000 mB gamma_butyrolactone + "
         "2000 mB Hydrogen | 10s");
  recipe("1000 mB gamma_butyrolactone + 1000 mB Methylamine -> "
         "1000 mB n_methyl_2_pyrrolidone + 1000 mB Water | 10s");
}
