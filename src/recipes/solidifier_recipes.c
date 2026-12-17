#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(SolidifierRelationRecipes, "solidifier", VOLT_ULV) {
  MATERIALS_FOR_EACH(mat) {
    char *ingot = Material_FormName("ingot", mat->name);
    char buf[512];
    snprintf(buf, sizeof(buf),
             "144mB molten_%s + ~1 Ingot Casting Mold -> 1 %s", mat->name,
             ingot);
    recipe(buf);
  }
}
