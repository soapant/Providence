#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "strbuf.h"

RECIPE_MODULE(FluidExtractorRecipes, "fluid_extractor", VOLT_ULV) {
  recipe("1 Glass -> 144mb Molten Glass");
}

static void RelationFluidExtractorMaterial(const MaterialData *mat) {
  char inName[192];
  Material_FormName(inName, sizeof(inName), "ingot", mat->name);
  StrBuf buf;
  SB_Init(&buf);
  SB_Printf(&buf, "1 %s -> 144mB molten_%s", inName, mat->name);
  recipe(buf.data);
  SB_Free(&buf);
}

RECIPE_MODULE(FluidExtractorRelationRecipes, "fluid_extractor", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationFluidExtractorMaterial);
}
