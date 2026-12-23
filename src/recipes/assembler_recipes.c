#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(AssemblerRecipes, "assembler", VOLT_ULV) {
  recipe("1 Tin Foil + 1 Paper -> 2 Capacitor");
  recipe("1 Rubber + 1 Paper -> 2 Gasket");
  recipe("2 O Ring + 1 Steel Ring + 900mB Molten Glass + 100mB formic acid + "
         "100mB Lubricant -> 3 Flask | 10s");
  recipe("1 Circuit Board + 2 Resistor + 2 Capacitor +"
         "200mB molten_solder -> 1 ULV Circuit | 5s");

  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Advanced Circuit Board + 4 SMD Resistor + "
                     "1 SMD Capacitor + 2 SMD Inductor + 6 Bismuth Fine Wire -> 1 LV Circuit | 15s");
  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Advanced Circuit Board + 2 SMD Resistor + "
                     "2 SMD Capacitor + 1 SMD Inductor + 1 SMD Transistor + "
                     "1 SMD Diode -> 2 LV Circuit | 5s");
  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Ceramic Tube + 2 Carbon Dust + 2 Tin Foil -> "
                     "4 SMD Resistor | 10s");
  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Ceramic Tube + 2 Bismuth Foil + 2 Tin Foil -> "
                     "4 SMD Capacitor | 10s");
  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Ceramic Tube + 4 Tin Fine Wire -> 4 SMD Inductor");
  recipe_tier(VOLT_LV, "1 Patterned Silicon Wafer + 2 Molding Compound + "
                       "2 Tin Foil -> 4 SMD Transistor | 5s");
  recipe_tier(VOLT_LV, "1 Patterned Silicon Wafer + 1 Molding Compound + "
                       "1 Tin Foil + 1 Silicon Dust -> 4 SMD Diode | 10s");
  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "2 Circuit Board + 1 Copper Clad Laminate + 2 Resin "
                     "-> 1 Advanced Circuit Board | 30s");
  recipe("8 Oak Planks -> 1 Chest | mode:8");
  recipe("8 Cobblestone -> 1 Furnace | mode:8");
  recipe_tier(VOLT_LV, "2 Steel Plate + 2 PVC Sheet + 1 Gasket -> "
                       "2 Chemical Casing | 20s");
  recipe_tier(VOLT_LV,
              "4 Chemical Casing + 2 PVC Pipe + 1 Agitator + "
              "1 LV Electric Pump + 1 Level Sensor + 2 Steel Baffles + "
              "1 LV Chemical Reactor -> 1 Large Chemical Reactor | 120s");
  recipe_tier(VOLT_LV,
              "4 ULV Machine Casing + 2 Steel Pipe + 2 LV Electric Pump + "
              "1 LV Miner + 2 Steel Baffles -> 1 Large Miner | 90s");
  VOLTAGES_FOR_EACH(td) {
    recipe_tier(td->tier,
                "8 material_plate -> 1 voltage_machine_casing | mode:8 | 8s");
    recipe_tier(td->tier,
                "1 voltage_machine_casing + 4 material_bolt + 2 material_plate "
                "+ 4 material_screw -> 1 voltage_machine_hull | 5s");
  }
}
