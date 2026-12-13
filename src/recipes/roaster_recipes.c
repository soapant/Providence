#include "recipes.h"
#include "module_init.h"

RECIPES("roaster",
    R(.tier = VOLT_LV, IN(RI("Calcite Dust", 1)), OUT(RI("Quicklime Dust", 1), RF("carbon_dioxide", 1000))),
    R(.tier = VOLT_MV, IN(RI("Coal Dust", 12)), OUT(RI("Ash Dust", 1))),
    R(.tier = VOLT_LV, .euPerTick = 32, IN(RI("Calcite Dust", 1)), OUT(RI("Quicklime Dust", 1), RF("carbon_dioxide", 100))),
);
