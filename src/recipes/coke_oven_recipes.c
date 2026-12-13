#include "recipes.h"
#include "module_init.h"

RECIPES("coke_oven",
    R(.tier = VOLT_MV, IN(RI("Raw Coal Ore", 10)), OUT(RI("Coke Dust", 4), RF("coal_gas", 20))),
);
