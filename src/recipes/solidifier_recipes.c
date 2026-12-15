#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

static void RelationSolidifierMaterial(const MaterialData *mat) {
  char ingot[192];
  Material_FormName(ingot, sizeof(ingot), "ingot", mat->name);
  char buf[512];
  snprintf(buf, sizeof(buf), "144mB molten_%s + ~1 Ingot Casting Mold -> 1 %s",
           mat->name, ingot);
  recipe(buf);
}

RECIPE_MODULE(SolidifierRelationRecipes, "solidifier", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationSolidifierMaterial);
}
