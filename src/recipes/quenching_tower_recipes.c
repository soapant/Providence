#include "recipes.h"
#include "module_init.h"

RECIPES("quenching_tower",
    R(.tier = VOLT_MV, IN(RF("tar", 500), RF("water", 500)), OUT(RF("tailings", 500), RF("flue_gas", 150), RF("water_saline", 250), RI("Soot Dust", 2))),
);
