#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(StampingPressRelationRecipes, "stamping_press", VOLT_ULV) {
  VOLTAGES_FOR_EACH(td) {
    recipe_tier(td->tier,
                "1 material_plate + 1 material_ring + 1 material_bolt -> "
                "1 material_base_cap");
    recipe_tier(td->tier,
                "1 material_plate + 1 material_foil + 1 material_bolt + "
                "1 Resin -> 1 material_busbar");
    recipe_tier(td->tier,
                "1 material_rod + 1 material_ring + 1 material_bolt -> "
                "1 material_cage");
    recipe_tier(td->tier, "1 material_plate + 1 material_screw + 1 Gasket -> "
                          "1 material_case");
    recipe_tier(td->tier,
                "1 material_plate + 1 material_frame + 1 material_bolt + "
                "1 Gasket -> 1 material_casing");
    recipe_tier(td->tier,
                "1 material_plate + 1 material_rollers + 1 material_bolt "
                "-> 1 material_channel");
    recipe_tier(td->tier,
                "1 material_rod + 1 material_plate + 1 material_bolt + 1 "
                "Cotter Pin -> 1 material_frame");
    recipe_tier(td->tier, "1 material_foil + 1 material_pipe + 1 Ceramic Fibre "
                          "Insulation -> 1 material_sheath");
  }
  recipe_tier_scoped(VOLT_LV, VOLT_MV,
                     "1 Lead Rod + 1 Lead Plate + 1 Lead Bolt + 1 "
                     "Cotter Pin -> 1 Lead Frame");
  recipe("1 Steel Plate -> 1 Steel Retainer");
  recipe("1 Tin Plate -> 1 Tin Case");
  recipe("1 Steel Plate -> 1 Screens | mode:1");
  recipe("1 Copper Plate -> 1 Copper Cathode Blank");
  recipe("6 Steel Plate -> 1 Steel Furnace Shell | mode:2");
  recipe("2 Steel Plate -> 1 Steel Baffles | mode:3");
  recipe("4 Steel Ingot -> 1 Steel I Beam");
  recipe("2 Steel Plate + 1 Steel Ingot -> 1 Extruder Mold Plate");
  recipe("2 Steel Plate + 1 Steel Rod -> 1 Extruder Mold Rod");
  recipe("3 Steel Rod -> 1 Extruder Mold Long Rod");
  recipe("2 Steel Plate + 1 Steel Bolt -> 1 Extruder Mold Bolt");
  recipe("2 Steel Plate + 1 Steel Ring -> 1 Extruder Mold Ring");
  recipe("2 Steel Plate + 1 Steel Gear -> 1 Extruder Mold Gear");
  recipe("2 Steel Gear -> 1 Extruder Mold Small Gear");
  recipe("2 Steel Plate + 1 Steel Rotor -> 1 Extruder Mold Rotor");
  recipe("2 Steel Plate + 1 Steel Foil -> 1 Extruder Mold Foil");
  recipe("4 Steel Block -> 1 Extruder Mold Block");
  recipe("2 Steel Plate + 1 Steel 1x Wire -> 1 Extruder Mold Wire");
  recipe("2 Steel Plate + 1 Steel Pipe -> 1 Extruder Mold Normal Pipe");
  recipe("2 Steel Ingot + 1 Steel Block -> 1 Ingot Casting Mold");
  recipe("2 Steel Block + 1 Steel Plate -> 1 Plate Casting Mold");
  recipe("2 Steel Rod + 1 Steel Ingot -> 1 Rod Casting Mold");
}
