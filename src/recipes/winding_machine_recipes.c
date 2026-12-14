#include "recipes.h"
#include "module_init.h"
#include "material_data.h"

static void SpringWindingMaterial(const MaterialData *mat) {
  char rod[128], spring[128];
  Material_FormName(rod, sizeof(rod), "rod", mat->name);
  Material_FormName(spring, sizeof(spring), "spring", mat->name);
  Recipe_AddTieredAt(VOLT_ULV, "2 %s -> 1 %s", rod, spring);
}

RECIPE_MODULE(WindingMachineRelationRecipes, "winding_machine", VOLT_ULV) {
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "2 material_wire_fine + 1 material_foil + 1 Resin + 1 "
                   "Ceramic Fibre Insulation -> 1 material_winding");
    recipe_tier(t, "2 material_wire_fine + 1 SMC Core + 1 Resin -> "
                   "1 material_coil");
    recipe_tier(t, "2 material_wire -> 1 material_spring");
  }
  MaterialData_ForEachMaterial(SpringWindingMaterial);
}
