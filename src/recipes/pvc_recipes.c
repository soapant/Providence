#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(PvcDistillationRecipes, "distillation_column", VOLT_LV) {
  recipe("1000 mB vacuum_distillate -> 400 mB naphtha + 300 mB gasoline + "
         "300 mB tar");
  recipe("1000 mB cracked_naphtha -> 500 mB ethylene + 200 mB propylene + "
         "100 mB 1_3_butadiene + 100 mB methane + 100 mB hydrogen | 10s");
  recipe("1000 mB washed_edc -> 950 mB 1_2_dichloroethane + 50 mB tar");
  recipe("1000 mB pyrolysis_gas -> 500 mB vinyl_chloride + "
         "500 mB hydrogen_chloride + 500 mB 1_2_dichloroethane");
}

RECIPE_MODULE(PvcChemicalRecipes, "chemical_reactor", VOLT_LV) {
  recipe("1000 mB naphtha + 500 mB steam -> 1200 mB cracked_naphtha | 10s");
  recipe("1000 mB ethylene + 1000 mB chlorine + ~100 mB ferric_chloride -> "
         "1000 mB crude_edc | 10s");
  recipe("1000 mB ethylene + 2000 mB hydrogen_chloride + 500 mB oxygen + "
         "~1 Cupric Chloride Dust -> 1000 mB crude_edc + 1000 mB water | 10s");
  recipe("1000 mB crude_edc + 250 mB sodium_hydroxide_solution -> "
         "1000 mB washed_edc + 250 mB wastewater | 10s");
  recipe("1 Copper Dust + 1000 mB chlorine -> 1 Cupric Chloride Dust | 5s");
  recipe("1 Calcium Carbide Dust + 2000 mB water -> 1000 mB acetylene + "
         "1 Slaked Lime Dust | 10s");
  recipe("1000 mB acetylene + 1000 mB hydrogen_chloride -> "
         "1000 mB vinyl_chloride | 10s");
  recipe("1000 mB vinyl_chloride + ~1000 mB water + ~100 mB "
         "hydrogen_peroxide -> 1 Damp PVC Resin | 20s");
}

RECIPE_MODULE(PvcHeaterRecipes, "fluid_heater", VOLT_LV) {
  recipe("1000 mB 1_2_dichloroethane -> 1000 mB pyrolysis_gas | 10s");
}

RECIPE_MODULE(PvcKilnRecipes, "kiln", VOLT_LV) {
  recipe("1 Slaked Lime Dust + 3 Carbon Dust -> 1 Calcium Carbide Dust + "
         "1000 mB carbon_monoxide | 20s");
}

RECIPE_MODULE(PvcDryerRecipes, "dryer", VOLT_LV) {
  recipe("1 Damp PVC Resin + 500 mB hot_air -> 1 PVC Resin + "
         "250 mB water_vapour | 10s");
}

RECIPE_MODULE(PvcCompoundingRecipes, "mixer", VOLT_LV) {
  recipe("2 PVC Resin + 1 Limestone Dust + 100 mB lubricant -> "
         "2 PVC Dry Blend | 10s");
}

RECIPE_MODULE(PvcExtrusionRecipes, "extruder", VOLT_LV) {
  recipe("PVC Dry Blend -> 2 PVC Pellets | 5s");
  recipe("PVC Pellets + ~1 Extruder Mold Normal Pipe -> 1 PVC Pipe | 5s");
  recipe("PVC Pellets + ~1 Extruder Mold Plate -> 1 PVC Sheet | 5s");
}
