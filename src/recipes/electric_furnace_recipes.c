#include "recipes.h"
#include "module_init.h"

RECIPES("electric_furnace",
    R(.tier = VOLT_ULV, .euPerTick = 2, .time = SEC(5), IN(RI("Sand", 1)), OUT(RI("Glass", 1))),
);
