#include "recipes.h"
#include "module_init.h"

RECIPES("tar_processing_unit",
    R(.tier = VOLT_MV, IN(RF("tar", 100), RF("steam", 100)), OUT(RF("middle_oil", 10), RF("creosote", 8), RF("anthracene_oil", 27), RF("pitch", 55))),
    R(.tier = VOLT_MV, IN(RF("middle_oil", 100), RF("steam", 100)), OUT(RF("light_oil", 50), RF("carbolic_oil", 50), RF("naphthalene_oil", 100))),
);
