#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(WindingMachineRelationRecipes, "winding_machine", VOLT_LV) {
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "2 material_wire_fine + 1 material_foil + 1 Resin + 1 "
                   "Ceramic Fibre Insulation -> 1 material_winding");
    recipe_tier(t, "2 material_wire_fine + 1 SMC Core + 1 Resin -> "
                   "1 material_coil");
    recipe_tier(t, "2 material_wire -> 1 material_spring");
  }
  recipe("2 Steel Rod -> 1 Steel Spring");
  recipe("2 Tin 1x Wire -> 1 Tin Spring");
  recipe("1 Kanthal 1x Wire -> 1 Kanthal Coil | form");
}
