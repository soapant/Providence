#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "strbuf.h"

static void RelationFurnaceMaterial(const MaterialData *mat) {
  if (!mat->hasOre)
    return;
  char inName[192], outName[192];
  Material_FormName(inName, sizeof(inName), "raw_ore", mat->name);
  Material_FormName(outName, sizeof(outName), "ingot", mat->name);
  StrBuf buf;
  SB_Init(&buf);
  SB_Printf(&buf, "6 %s -> 1 %s", inName, outName);
  recipe(buf.data);
  SB_Free(&buf);
}

RECIPE_MODULE(FurnaceRelationRecipes, "furnace", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationFurnaceMaterial);
  recipe("1 Sand -> 1 Glass");
}
