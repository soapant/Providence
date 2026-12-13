#include "recipes.h"
#include "module_init.h"

RECIPES("neutralizer",
    R(.tier = VOLT_EV, .euPerTick = 32, IN(RF("acid_tailings", 1000), RI("Calcite Dust", 1)), OUT(RF("water", 1000), RI("Slag Dust", 1))),
);
