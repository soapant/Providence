#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(ChemicalReactorRecipes, "chemical_reactor", VOLT_ULV) {
  recipe("6 Washed Pulp Dust + 250 mB Bleach Solution -> 6 Bleached Pulp Dust "
         "+ 250 mB Spent Bleach Liquor");
  recipe("1 Sodium Hydroxide Dust + 250 mB Chlorine + 750 mB Water -> "
         "1000 mB Bleach Solution");
  recipe("1 Soda Ash Dust + 1 Slaked Lime Dust + 1000 mB Raw Brine -> "
         "1 Brine Sludge Dust + 1000 mB Purified Brine");
  recipe("1 Slaked Lime Dust + 1000 mB Raw Brine -> "
         "2 Brine Sludge Dust + 500 mB Purified Brine");
  recipe("1000 mB Purified Brine + 250 mB Ammonia + 250 mB Carbon Dioxide -> "
         "2 Sodium Bicarbonate Dust + 500 mB Ammonium Chloride Solution");
  recipe("1 Slaked Lime Dust + 500 mB Ammonium Chloride Solution -> "
         "250 mB Ammonia + 500 mB Calcium Chloride Solution");
  recipe("1000 mB Butane -> 800 mB 1_3_butadiene + 400 mB Hydrogen");
  recipe("1000 mB Methane -> 600 mB Ethylene + 400 mB Hydrogen");
  recipe("1 Coal Dust + 2000 mB Hydrogen -> 250 mB Benzene + "
         "500 mB Methane");
  recipe("1000 mB Natural Gas -> 500 mB Hydrogen Sulfide + "
         "500 mB Methane");
  recipe("500 mB Hydrogen Sulfide + 250 mB Oxygen -> 1 Sulfur Dust + "
         "500 mB Water");
  recipe("500 mB Sulfur Dioxide + 250 mB Oxygen + ~1 Catalyst -> "
         "500 mB Sulfur Trioxide");
  recipe("750 mB Benzene + 250 mB Ethylene -> 1000 mB Styrene + "
         "250 mB Hydrogen");
  recipe("250 mB Styrene + 750 mB 1_3_butadiene + 1000 mB Water + "
         "1 Salt Dust + 1 Sodium Hydroxide Dust -> "
         "2000 mB Styrene Butadiene Rubber");
  recipe("1000 mB 1_3_butadiene + 1000 mB Water + 1 Salt Dust + "
         "1 Sodium Hydroxide Dust -> 2000 mB Polybutadiene Rubber");
  recipe("1000 mB Carbon Monoxide + 1 Sodium Hydroxide Dust -> "
         "1000 mB Sodium Formate");
  recipe("1000 mB Sodium Formate + 500 mB Sulfuric Acid -> "
         "1000 mB Formic Acid + 1 Sodium Sulfate Dust");
  recipe("1000 mB Styrene Butadiene Rubber + 100 mB Formic Acid -> "
         "1 Rubber + 900 mB Water");
  recipe("1000 mB Polybutadiene Rubber + 100 mB Formic Acid -> "
         "1 Rubber + 900 mB Water");
  recipe("1000 mB Hydrogen + 1000 mB Chlorine -> 1000 mB Hydrochloric Acid");
  recipe("1000 mB Purified Brine + 1000 mB Ammonia + 1000 mB Carbon Dioxide "
         "-> 1000 mB Sodium Carbonate + 1000 mB Ammonium Chloride");
  recipe("1000 mB Methane + 1000 mB Ammonia + 1000 mB Oxygen -> "
         "1000 mB Cyanide Solution");
  recipe("500 mB Oil + 1 Sodium Hydroxide Dust -> 1 Grease");
  recipe("1 Copper Clad Laminate + 250 mB Ferric Chloride -> "
         "1 Circuit Board + 250 mB Acid Tailings");
  recipe("1 Iron Dust + 2 Silica Dust -> 1 Catalyst");
  recipe("1 Magnesium Dust + 500 mB Oxygen -> 1 Magnesium Oxide Dust");
  recipe("1 Sodium Sulfate Dust + 2 Carbon Dust -> 1 Sodium Sulfide Dust + "
         "500 mB Carbon Dioxide");
  recipe("1 Alumina Dust + 2 Silica Dust + 500 mB Water -> 1 Kaolin Dust");
  recipe("1 Carbon Dust + 1000 mB Steam -> 1000 mB Carbon Monoxide + "
         "1000 mB Hydrogen");
  recipe("1 Iron Dust + 1000 mB Hydrochloric Acid -> "
         "1000 mB Ferrous Chloride + 1000 mB Hydrogen");
  recipe("1000 mB Ferrous Chloride + 500 mB Chlorine -> "
         "1000 mB Ferric Chloride");
  recipe("1000 mB Vacuum Distillate + 250 mB Steam -> 750 mB Raffinate + "
         "500 mB Aromatic Extract");
  recipe("1000 mB Dewaxed Oil + 250 mB Hydrogen -> 1000 mB Lubricant + "
         "250 mB Steam");
}

RECIPE_MODULE(ChemicalReactorRecipesIV, "chemical_reactor", VOLT_IV) {
  recipe("1000 mB Sodium Aluminate Solution + 1000 mB Carbon Dioxide -> "
         "2 Aluminium Hydroxide Dust + 1000 mB Sodium Carbonate");
  recipe("1000 mB Sodium Carbonate + 2 Aluminium Hydroxide Dust + "
         "1000 mB Hydrogen Fluoride -> 1000 mB Cryolite + 1000 mB Water");
}

RECIPE_MODULE(ChemicalReactorRecipesHV, "chemical_reactor", VOLT_HV) {
  recipe("2 Concentrated Fluorite + 1000 mB Sulfuric Acid -> "
         "1000 mB Hydrogen Fluoride + 1000 mB Acid Tailings");
}
