#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(ResearcherRelationRecipes, "researcher", VOLT_ULV) {
  recipe("1 Flask + 3 ULV Circuit + 250mb Hydrogen Peroxide + 300mb "
         "Photoresist -> 1 LV Science | 20s");
}
