#include "recipes.h"
#include "module_init.h"

RECIPES("electrolyzer",
    R(.tier = VOLT_LV, .euPerTick = 32, IN(RF("water", 1000)), OUT(RF("oxygen", 500), RF("hydrogen", 1000))),
    R(.tier = VOLT_LV, .euPerTick = 32, IN(RF("air", 1000)), OUT(RF("nitrogen", 780), RF("oxygen", 210), RF("argon", 10))),
    R(.tier = VOLT_MV, IN(RF("brine", 1000)), OUT(RF("chlorine", 250), RF("hydrogen", 250), RF("alkali_solution", 500))),
    R(.tier = VOLT_EV, .euPerTick = 128, IN(RF("magnesium_chloride", 1000)), OUT(RF("molten_magnesium", 500), RF("chlorine", 500))),
);
