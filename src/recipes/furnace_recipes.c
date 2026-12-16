#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

static void RelationFurnaceMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  char inName[192], outName[192];
  Material_FormName(inName, sizeof(inName), "raw_ore", mat->name);
  Material_FormName(outName, sizeof(outName), "ingot", mat->name);
  char buf[512];
  snprintf(buf, sizeof(buf), "3 %s -> 1 %s", inName, outName);
  recipe(buf);
}

RECIPE_MODULE(FurnaceRelationRecipes, "furnace", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationFurnaceMaterial);
  recipe("2 Oak Log -> 1 Charcoal Dust");
  recipe("1 Steel Dust -> 1 Steel Ingot");
  recipe("1 Cast Iron Dust -> 1 Cast Iron Ingot");
  recipe("1 Solder Dust -> 1 Solder Ingot");
}
