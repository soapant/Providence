#include "recipes.h"
#include "module_init.h"
#include "material_data.h"


RECIPE_MODULE(WindingMachineRelationRecipes, "winding_machine", VOLT_ULV) {
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "2 material_wire_fine + 1 material_foil + 1 Resin + 1 "
                   "Ceramic Fibre Insulation -> 1 material_winding");
    recipe_tier(t, "2 material_wire_fine + 1 SMC Core + 1 Resin -> "
                   "1 material_coil");
    recipe_tier(t, "2 material_wire -> 1 material_spring");
  }
  Recipes_ForEachMaterial(MAT_FILTER_ALL, VOLT_ULV, "2 %{rod} -> 1 %{spring}");
}
