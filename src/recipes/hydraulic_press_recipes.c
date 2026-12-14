#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(HydraulicPressRelationRecipes, "hydraulic_press", VOLT_ULV) {
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "1 material_pipe + 1 Lip Seal + 1 Mechanical Seal + 1 "
                   "Grease -> 1 material_gland");
  }
  recipe("1 Cast Iron Ingot -> 1 Cast Iron Housing");
  recipe("2 Steel Ingot -> 4 Steel Grinding Balls");
  recipe("2 Molding Compound -> 1 Molded Housing");
  recipe("2 Steel Ingot + 1 Ceramic Fibre Insulation -> 1 Cryostat");
  recipe("1 Rubber -> 2 O Ring");
  recipe("1 Steel Plate + 1 Steel Pipe -> 1 Steel Gas Tank");
  recipe("1 Stainless Steel Plate + 1 Stainless Steel Pipe -> "
         "1 Stainless Steel Gas Tank");
  recipe("2 Kaolin Dust + 1 Silica Dust -> 1 Unfired Ceramic Tile");
}
