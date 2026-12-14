#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(GrinderRelationRecipes, "grinder", VOLT_ULV) {
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_ring + 1 material_foil + 1 Grease -> "
                   "1 material_piston_ring");
  }
  recipe("1 Steel Ingot -> 2 Steel Ball");
  recipe("1 Silicon Ingot -> 2 Silicon Die");
  recipe("1 Quartz Dust -> 1 Piezo Disc");
  recipe("1 Neodymium Ingot -> 2 Neodymium Magnet");
  recipe("1 Sand -> 1 Silica Dust");
  recipe("1 Charcoal Dust -> 1 Carbon Dust");
  recipe("1 Iron Ingot -> 1 Iron Dust");
  recipe("1 Cobblestone -> 1 Stone Dust | 10s");
}
