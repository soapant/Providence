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
  recipe("8 Oak Planks -> 1 Crate | mode:8");
  recipe("8 Cobblestone -> 1 Furnace | mode:8");
  VOLTAGES_FOR_EACH(td) {
    recipe_tier(td->tier,
                "4 material_plate -> 1 voltage_machine_casing | mode:8 | 8s");
  }
}

RECIPE_MODULE(AssemblerRecipesMV, "assembler", VOLT_MV) {
  recipe("1 Sintered Tantalum Contact + 2 Tantalum Fine Wire + 1 Molding "
         "Compound -> 1 Tantalum Signal Contact | 8s");
  recipe("1 Tantalum Signal Contact + 1 Alumina Dust + 1 Steel Foil -> 1 "
         "Tantalum Sense Housing | 8s");
  recipe("1 Tantalum Sense Housing + 1 Gold Fine Wire + 1 Lead Frame + 1 "
         "Molding Compound -> 1 Tantalum Sense Element | 10s");
  recipe("1 Steel Gear + 1 Chromium Rod + 2 Copper Fine Wire -> 1 Servo "
         "Armature | 8s");
  recipe("2 Ferrite Core + 2 Copper Fine Wire + 1 Molding Compound -> 1 Servo "
         "Coil Pack | 8s");
  recipe("1 Servo Armature + 1 Servo Coil Pack + 2 Steel Fine Wire -> 1 Wound "
         "Servo Rotor | 10s");
  recipe("1 Wound Servo Rotor + 1 Steel Gear + 2 Steel Bolt + 1 Molding "
         "Compound -> 1 Ferrite Servo Assembly | 10s");
}
