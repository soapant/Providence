#include "recipes.h"
#include "module_init.h"

RECIPES("acid_plant",
    R(.tier = VOLT_MV, IN(RF("sulfur_dioxide", 1000), RF("oxygen", 500), RF("water", 500)), OUT(RF("sulfuric_acid", 1000))),
);
