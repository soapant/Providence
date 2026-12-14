#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(LatheRelationRecipes, "lathe", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_pipe + 1 material_ring + 1 material_plate -> "
                   "1 material_barrel");
    recipe_tier(t, "1 material_rod + 1 Grease -> 2 material_pin");
    recipe_tier(t, "1 material_plate + 1 material_ring + 1 "
                   "material_piston_ring + 1 O Ring -> 1 material_piston_head");
    recipe_tier(t, "1 material_rod + 1 material_pin + 1 Lip Seal + 1 Grease "
                   "-> 1 material_piston_rod");
    recipe_tier(t, "1 material_gear + 1 material_ring + 1 Ball Bearing + 1 "
                   "Grease -> 1 material_pulley");
    recipe_tier(t, "1 material_rod + 1 material_ring + 1 Ball Bearing + 1 "
                   "Grease -> 1 material_rollers");
    recipe_tier(t, "1 material_rotor + 1 material_plate + 1 material_ring + "
                   "1 Ball Bearing -> 1 material_impeller");
    recipe_tier(t, "1 material_ingot -> 1 material_rod_long");
  }
  recipe("1 Steel Rod -> 1 Steel Shaft");
  recipe("1 Steel Rod -> 1 Steel Leadscrew");
  recipe("1 Steel Rod -> 1 Steel Linear Guide");
  recipe("1 Cast Iron Ingot -> 1 Cast Iron Headstock");
  recipe("1 Cast Iron Ingot + 1 Steel Rod -> 1 Tailstock");
  recipe("1 Steel Ingot -> 1 Steel Lathe Chuck");
  recipe("1 Copper Rod -> 2 Contact Tip");
  recipe("1 Copper Rod -> 2 Contact Pin");
  recipe("1 Oak Planks -> 2 Dowel Pin");
}
