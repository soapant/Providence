#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

static void RelationGrinderDust(const MaterialData *mat) {
  char ingot[192], dust[192], buf[512];
  Material_FormName(ingot, sizeof(ingot), "ingot", mat->name);
  Material_FormName(dust, sizeof(dust), "dust", mat->name);
  if (Item_FromName(ingot) == ITEM_NONE ||
      Item_FromName(dust) == ITEM_NONE)
    return;
  snprintf(buf, sizeof(buf), "1 %s -> 1 %s@90%%", ingot, dust);
  recipe(buf);
}

RECIPE_MODULE(GrinderRelationRecipes, "grinder", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationGrinderDust);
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
  recipe("1 Cobblestone -> 1 Stone Dust | 10s");
}
