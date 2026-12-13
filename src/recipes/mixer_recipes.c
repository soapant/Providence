#include "recipes.h"
#include "module_init.h"

RECIPES("mixer",
    R(.tier = VOLT_EV, IN(RI("Quicklime Dust", 1), RF("water", 1000)), OUT(RF("alkali_solution", 1000))),
    R(.tier = VOLT_ULV, .euPerTick = 2, IN(RF("water", 1000), RF("alkali_solution", 100)), OUT(RF("flotation_water", 1100))),
    R(.tier = VOLT_MV, IN(RI("Tailings Dust", 1), RI("Coal Dust", 4), RI("Sand", 5), RI("Ash Dust", 5), RF("creosote", 30)), OUT(RI("Comb Dust", 7))),
    R(.tier = VOLT_MV, IN(RI("Sand", 30), RI("Rich Clay Dust", 35)), OUT(RI("Stone Brick Dust", 20))),
);
