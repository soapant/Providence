#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

RECIPE_MODULE(ResearcherULV, "researcher", VOLT_ULV) {
  recipe("1 Flask + 3 ULV Circuit + 250mb Hydrogen Peroxide + 300mb "
         "Photoresist -> 1 LV Science | 60s");
}

RECIPE_MODULE(ResearcherLV, "researcher", VOLT_LV) {
  recipe("1 LV Science + 3 LV Circuit + 3 PVC Sheet + 16 SMD Transistor + 16 "
         "SMD Diode + 1b TMAH Solution -> 1 MV Science | 60s");
}

RECIPE_MODULE(ResearcherMV, "researcher", VOLT_MV) {
  recipe("1 MV Science + 3 MV Circuit + 2 Tantalum Sense Element + 1 Chromia "
         "Reference Cell + 2 Ferrite Servo Assembly -> 1 HV Science | 120s");
}
