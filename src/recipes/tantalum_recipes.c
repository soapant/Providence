#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(TantalumBeneficiationRecipes, "crusher", VOLT_MV) {
  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "2 Raw Tantalite Ore -> 2 Crushed Tantalite + 1 Quartz Dust | 6s");
}

RECIPE_MODULE(TantalumWashingRecipes, "ore_washer", VOLT_MV) {
  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "2 Crushed Tantalite + 1000 mB Water -> 2 Washed Tantalite "
      "+ 1 Pegmatite Tailings Dust + 250 mB Ore Slurry | 8s");
}

RECIPE_MODULE(TantalumSeparationRecipes, "magnetic_separator", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "4 Washed Tantalite -> 3 Coltan Concentrate Dust "
                     "+ 1 Magnetite Dust + 1 Cassiterite Dust | 10s");
}

RECIPE_MODULE(TantalumDigestionRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "2 Coltan Concentrate Dust + 2000 mB Hydrofluoric Acid + 500 mB Sulfuric "
      "Acid -> "
      "1000 mB Mixed Ta-Nb Fluoride Liquor + 1000 mB Acidic Waste | 15s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1000 mB Mixed Ta-Nb Fluoride Liquor + 500 mB MIBK Solvent -> "
      "500 mB Fluorotantalate Liquor + 500 mB Fluoroniobate Liquor | 14s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "500 mB Fluorotantalate Liquor + 2 Potassium Chloride Dust -> "
      "1 Potassium Heptafluorotantalate Dust + 500 mB Spent Acid Liquor | 12s");
}

RECIPE_MODULE(TantalumReductionRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Potassium Heptafluorotantalate Dust + 5 Sodium Dust -> "
                     "1 Raw Tantalum Sponge Dust + 2 Potassium Fluoride Dust + "
                     "5 Sodium Fluoride Dust | 20s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1 Raw Tantalum Sponge Dust + 1000 mB Water -> "
      "1 Tantalum Powder Dust + 1000 mB Fluoride Wash Water | 10s");
}

RECIPE_MODULE(TantalumSinteringRecipes, "kiln", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Tantalum Powder Dust + 1000 mB Argon -> "
                     "2 Tantalum Ingot + 1000 mB Argon | 15s");
}

RECIPE_MODULE(TantalumPressRecipes, "compressor", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Tantalum Dust -> 4 Tantalum Pellet | 4s");
}

RECIPE_MODULE(TantalumKilnRecipes, "kiln", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "4 Tantalum Pellet + 4 Tantalum Fine Wire -> "
                     "4 Sintered Tantalum Anode | 20s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Ferrite Dust -> 4 Ferrite Core | 15s");
}

RECIPE_MODULE(TantalumElectrolyzerRecipes, "electrolyzer", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "4 Sintered Tantalum Anode + 200 mB Sulfuric Acid -> "
                     "4 Anodized Tantalum Anode + 200 mB Sulfuric Acid | 10s");
}

RECIPE_MODULE(TantalumReactorRecipes, "chemical_reactor", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "4 Anodized Tantalum Anode + 1 Manganese Dioxide Dust -> "
                     "4 Coated Tantalum Anode | 10s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Ceramic Tube + 1 Tantalum Dust + 500 mB Nitrogen -> "
                     "1 Tantalum Film Tube | 10s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "4 Iron Oxide Dust + 1 Manganese Dioxide Dust + "
                     "1 Zinc Oxide Dust -> 6 Ferrite Dust | 10s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Copper Clad Laminate + 1 Cupric Chloride Dust -> "
                     "2 Etched Copper Core | 8s");
}

RECIPE_MODULE(TantalumCompRecipes, "assembler", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Patterned Silicon Wafer + 1 Tantalum Dust + "
                     "2 Molding Compound + 2 Tin Foil -> "
                     "4 Tantalum Transistor | 8s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "2 Glass Fibre + 1 Resin -> 2 Prepreg | 8s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "2 Etched Copper Core + 2 Prepreg -> 1 Laminated Board | 15s");

  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Plated Laminated Board + 2 Prepreg + "
                     "2 Copper Clad Laminate -> 1 HDI Board");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1 Patterned Silicon Wafer + 2 Lead Frame + "
      "2 Gold Fine Wire + 2 Molding Compound + 1 Tantalum Dust -> "
      "2 Microcontroller | 15s");

  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "4 Coated Tantalum Anode + 2 Carbon Dust + 1 Silver Dust + "
      "2 Tin Foil + 1 Molding Compound -> "
      "4 Tantalum Capacitor | 10s");
  recipe_tier_scoped(
      VOLT_LV, VOLT_MV,
      "1 Tantalum Film Tube + 2 Tin Foil + 1 Molding Compound -> "
      "4 Tantalum Resistor | 10s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Ferrite Core + 4 Tin Fine Wire + 1 Molding Compound -> "
                     "4 Tantalum Inductor | 10s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Patterned Silicon Wafer + 1 Tantalum Dust + "
                     "1 Molding Compound + 1 Tin Foil -> "
                     "4 Tantalum Diode | 10s");
}

RECIPE_MODULE(MvBoardExtruderRecipes, "extruder", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "3 Silica Dust + 1 Calcite Dust -> "
                     "4 Glass Fibre | 12s");
}

RECIPE_MODULE(MvBoardElectrolyzerRecipes, "electrolyzer", VOLT_MV) {
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Manganese Dust + 200 mB Sulfuric Acid -> "
                     "1 Manganese Dioxide Dust + 200 mB Sulfuric Acid | 12s");
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Laminated Board + 1 Copper Plate + 200 mB Water -> "
                     "1 Plated Laminated Board | 15s");
}
