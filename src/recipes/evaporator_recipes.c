#include "recipes.h"
#include "module_init.h"

RECIPES("evaporator",
    R(.tier = VOLT_MV, IN(RF("tailings", 100)), OUT(RI("Tailings Dust", 4), RF("acidgas", 15))),
    R(.tier = VOLT_MV, IN(RF("tailings", 250)), OUT(RF("water", 100), RF("coal_slurry", 150))),
    R(.tier = VOLT_MV, IN(RF("water", 1000)), OUT(RF("steam", 1000))),
    R(.tier = VOLT_MV, IN(RF("water_saline", 250)), OUT(RF("water", 200), RI("Rock Salt Dust", 1))),
    R(.tier = VOLT_MV, IN(RF("spent_brine", 1000)), OUT(RF("brine", 500), RI("Salt Dust", 1))),
);
