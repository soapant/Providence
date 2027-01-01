#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ChemicalReactorRecipes, "chemical_reactor", VOLT_ULV) {
  recipe("6 Washed Pulp Dust + 250 mB Bleach Solution -> 6 Bleached Pulp Dust "
         "+ 250 mB Spent Bleach Liquor | 10s");
  recipe("1 Sodium Hydroxide Dust + 250 mB Chlorine + 750 mB Water -> 1000 mB "
         "Bleach Solution | 5s");
  recipe("1 Sulfur Dust + 1000 mB Oxygen -> 1000 mB Sulfur Dioxide | 5s");
  recipe("1 Soda Ash Dust + 1 Slaked Lime Dust + 4000 mB Raw Brine -> 4 Brine "
         "Sludge Dust + 4000 mB Purified Brine | 10s");
  recipe("1 Slaked Lime Dust + 1000 mB Raw Brine -> 2 Brine Sludge Dust + 500 "
         "mB Purified Brine | 10s");
  recipe("1000 mB Purified Brine + 250 mB Ammonia + 250 mB Carbon Dioxide -> 4 "
         "Sodium Bicarbonate Dust + 500 mB Ammonium Chloride Solution | 10s");
  recipe("1 Slaked Lime Dust + 500 mB Ammonium Chloride Solution -> 250 mB "
         "Ammonia + 500 mB Calcium Chloride Solution | 10s");
  recipe("1000 mB Butane -> 800 mB 1_3_butadiene + 400 mB Hydrogen | 10s");
  recipe("1000 mB Methane -> 600 mB Ethylene + 400 mB Hydrogen | 10s");
  recipe("1 Coal Dust + 2000 mB Hydrogen -> 250 mB Benzene + 500 mB Methane | "
         "20s");
  recipe(
      "1000 mB Natural Gas -> 500 mB Hydrogen Sulfide + 500 mB Methane | 10s");
  recipe("500 mB Hydrogen Sulfide + 250 mB Oxygen -> 1 Sulfur Dust + 500 mB "
         "Water | 10s");
  recipe("500 mB Hydrogen Sulfide + 750 mB Oxygen + ~1 Catalyst -> "
         "500 mB Sulfur Dioxide + 500 mB Water | 10s");
  recipe("750 mB Benzene + 250 mB Ethylene -> 1000 mB Styrene + 250 mB "
         "Hydrogen | 10s");
  recipe("250 mB Styrene + 750 mB 1_3_butadiene + 1000 mB Water + 1 Salt Dust "
         "+ 1 Sodium Hydroxide Dust -> 2000 mB Styrene Butadiene Rubber | 20s");
  recipe("1000 mB 1_3_butadiene + 1000 mB Water + 1 Salt Dust + 1 Sodium "
         "Hydroxide Dust -> 2000 mB Polybutadiene Rubber | 20s");
  recipe("1000 mB Carbon Monoxide + 1 Sodium Hydroxide Dust -> 1000 mB Sodium "
         "Formate | 10s");
  recipe("1000 mB Sodium Formate + 500 mB Sulfuric Acid -> 1000 mB Formic Acid "
         "+ 1 Sodium Sulfate Dust | 10s");
  recipe("1000 mB Styrene Butadiene Rubber + 100 mB Formic Acid -> 1 Rubber + "
         "900 mB Water | 10s");
  recipe("1000 mB Polybutadiene Rubber + 100 mB Formic Acid -> 1 Rubber + 900 "
         "mB Water | 10s");
  recipe(
      "1000 mB Hydrogen + 1000 mB Chlorine -> 2000 mB Hydrochloric Acid | 5s");
  recipe("1000 mB Methane + 1000 mB Ammonia + 1000 mB Oxygen -> 1000 mB "
         "Cyanide Solution | 15s");
  recipe("500 mB Oil + 1 Sodium Hydroxide Dust -> 1 Grease | 10s");
  recipe("1 Copper Clad Laminate + 250 mB Ferric Chloride -> 1 Circuit Board + "
         "250 mB Acid Tailings | 60s");
  recipe("1 Tin Dust + 2 Silica Dust -> 1 Catalyst | 10s");
  recipe("1 Magnesium Dust + 500 mB Oxygen -> 1 Magnesium Oxide Dust | 10s");
  recipe("1 Sodium Sulfate Dust + 2 Carbon Dust -> 1 Sodium Sulfide Dust + 500 "
         "mB Carbon Dioxide | 20s");
  recipe(
      "1 Alumina Dust + 2 Silica Dust + 500 mB Water -> 1 Kaolin Dust | 10s");
  recipe("1 Carbon Dust + 1000 mB Steam -> 1000 mB Carbon Monoxide + 1000 mB "
         "Hydrogen | 10s");
  recipe("1 Iron Dust + 1000 mB Hydrochloric Acid -> 1000 mB Ferrous Chloride "
         "+ 1000 mB Hydrogen | 10s");
  recipe("1000 mB Ferrous Chloride + 500 mB Chlorine -> 1000 mB Ferric "
         "Chloride | 10s");
  recipe("1000 mB Vacuum Distillate + 250 mB Steam -> 750 mB Raffinate + 500 "
         "mB Aromatic Extract | 10s");
  recipe("1000 mB Vacuum Distillate + 250 mB Naphthalene Oil -> 750 mB "
         "Raffinate + 500 mB Aromatic Extract | 10s");
  recipe("1000 mB Dewaxed Oil + 250 mB Hydrogen -> 1000 mB Lubricant + 250 mB "
         "Steam | 10s");
  recipe("1000 mB Nitrogen + 3000 mB Hydrogen + ~1 Catalyst -> "
         "2000 mB Ammonia | 10s");
  recipe("1000 mB Gasoline + ~1 Catalyst -> 750 mB Reformate + "
         "750 mB Hydrogen | 15s");
  recipe("500 mB Propane + 1500 mB Steam + ~1 Catalyst -> "
         "1500 mB Carbon Monoxide + 3500 mB Hydrogen | 15s");
  recipe("500 mB Carbon Monoxide + 500 mB Steam -> "
         "500 mB Carbon Dioxide + 500 mB Hydrogen | 10s");
  recipe("1000 mB Ore Slurry -> "
           "700 mB Process Water + 1 Tailings Dust + "
           "1 Stone Dust @60% + 1 Stone Dust @25% | 12s");
  recipe("1000 mB Process Water + 1 Slaked Lime Dust -> "
           "900 mB Water + 1 Gypsum Dust @50% + "
           "1 Tailings Dust @20% | 10s");
}

RECIPE_MODULE(ChemicalReactorRecipesIV, "chemical_reactor", VOLT_IV) {
  recipe("1000 mB Sodium Aluminate Solution + 1000 mB Carbon Dioxide -> "
         "2 Aluminium Hydroxide Dust + 1000 mB Sodium Carbonate");
  recipe("1000 mB Sodium Carbonate + 2 Aluminium Hydroxide Dust + "
         "1000 mB Hydrogen Fluoride -> 1000 mB Cryolite + 1000 mB Water");
}

RECIPE_MODULE(SilicateLeachRecipes, "chemical_reactor", VOLT_LV) {
  recipe("1 Mixed Feldspar Dust + 1000 mB Sulfuric Acid + 1000 mB Water -> "
         "1 Silica Dust + 1 Gypsum Dust @50% + "
         "1000 mB Pregnant Leach Solution | 30s");
  recipe("1 Albite Dust + 1000 mB Sulfuric Acid + 1000 mB Water -> "
         "1 Silica Dust + 1 Sodium Sulfate Dust @30% + "
         "1000 mB Pregnant Leach Solution | 30s");
  recipe("1 Anorthite Dust + 1000 mB Sulfuric Acid + 1000 mB Water -> "
         "1 Silica Dust + 1 Gypsum Dust @60% + "
         "1000 mB Pregnant Leach Solution | 30s");
  recipe("1 Biotite Dust + 1000 mB Sulfuric Acid + 1000 mB Water -> "
         "1 Mica Dust + 1000 mB Pregnant Leach Solution | 20s");
  recipe("1 Hornblende Dust + 1000 mB Sulfuric Acid + 1000 mB Water -> "
         "1 Silica Dust + 1000 mB Pregnant Leach Solution | 20s");
  recipe("1000 mB Pregnant Leach Solution + 1 Potash Dust -> "
         "1 Jarosite Dust + 1000 mB Iron Free Solution | 10s");
  recipe("1000 mB Final Brine + 1000 mB Carbon Dioxide -> "
         "1 Calcite Dust + 1000 mB Mother Liquor | 10s");
}

RECIPE_MODULE(HydrofluoricAcidRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1000 mB Benzene + 1000 mB Propylene -> "
                     "1000 mB Acetone + 1000 mB Phenol | 10s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Potassium Dust + 1000 mB Chlorine -> "
                     "1 Potassium Chloride Dust | 5s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Fluorite Dust + 1000 mB Sulfuric Acid -> "
                     "1000 mB Hydrogen Fluoride | 8s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1000 mB Hydrogen Fluoride + 1000 mB Water -> "
                     "1000 mB Hydrofluoric Acid | 5s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1000 mB Hydrogen + 1000 mB Fluorine -> 1000 mB Hydrofluoric Acid | 20s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2000 mB Acetone + 1000 mB Hydrogen -> "
                     "1000 mB MIBK Solvent + 1000 mB Water | 14s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Potassium Carbonate Dust + 2 Carbon Dust -> "
                     "2 Potassium Dust + 300 mB Carbon Monoxide | 15s");
}
