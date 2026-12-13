#include "recipes.h"
#include "module_init.h"

RECIPES("distillation_column",
    R(.tier = VOLT_MV, IN(RI("Raw Coal Ore", 10)), OUT(RI("Coal Dust", 3), RF("tar", 30), RF("coal_gas", 60), RIO("Iron Oxide Dust", 1, 20))),
    R(.tier = VOLT_MV, IN(RI("Coal Dust", 10)), OUT(RF("coal_gas", 40), RF("tar", 50), RI("Coke Dust", 6), RIO("Iron Oxide Dust", 1, 30))),
    R(.tier = VOLT_MV, IN(RI("Coal Dust", 10), RI("Stone Dust", 1)), OUT(RF("tar", 70))),
    R(.tier = VOLT_MV, IN(RI("Coke Dust", 20)), OUT(RF("coal_gas", 20), RF("tar", 20), RI("Ash Dust", 1))),
    R(.tier = VOLT_MV, IN(RF("pitch", 100), RF("steam", 100)), OUT(RI("Coke Dust", 10), RF("hydrogen", 10), RF("light_oil", 20), RF("naphthalene_oil", 20), RF("anthracene_oil", 30))),
    R(.tier = VOLT_MV, IN(RF("tar", 350)), OUT(RF("flue_gas", 200), RF("carbon_dioxide", 50), RF("aromatics", 100), RI("Rich Clay Dust", 1))),
    R(.tier = VOLT_MV, IN(RF("tar", 120)), OUT(RF("light_oil", 50), RF("tall_oil", 50), RF("aromatics", 20))),
    R(.tier = VOLT_MV, IN(RF("tar", 100)), OUT(RF("xylenol", 5))),
    R(.tier = VOLT_MV, IN(RF("tar", 100), RI("Raw Coal Ore", 1), RF("steam", 100)), OUT(RF("carbolic_oil", 10), RF("coal_gas", 35), RI("Ash Dust", 1), RIO("Rich Clay Dust", 1, 30))),
    R(.tier = VOLT_MV, IN(RF("coal_slurry", 200)), OUT(RF("aromatics", 50), RF("benzene", 50))),
    R(.tier = VOLT_MV, .euPerTick = 16, IN(RF("sodium_hydroxide_solution", 1000)), OUT(RF("sodium_hydroxide_solution", 750), RF("water", 250))),
);
