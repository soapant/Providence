#include "recipes.h"
#include "module_init.h"

RECIPES("filter_press",
    R(.tier = VOLT_LV, .euPerTick = 32, IN(RF("ore_slurry", 1000)), OUT(RF("water", 1000), RI("Stone Dust", 1))),
    R(.tier = VOLT_LV, .euPerTick = 32, IN(RF("tailings", 1000)), OUT(RF("water", 1000), RI("Tailings Dust", 1))),
    R(.tier = VOLT_MV, IN(RF("flue_gas", 100)), OUT(RI("Ash Dust", 2))),
    R(.tier = VOLT_MV, IN(RF("red_mud", 1000)), OUT(RF("sodium_hydroxide_solution", 250), RF("tailings", 500), RI("Slag Dust", 1))),
);
