#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(HvControlPartRecipes, "mixer", VOLT_MV) {
  recipe("1 Chromium Trioxide Oxide Dust + 2 Alumina Dust + 1 Manganese Dioxide Dust -> 2 Chromia Reference Paste | 10s");
}

RECIPE_MODULE(HvControlPartKilnRecipes, "kiln", VOLT_MV) {
  recipe("1 Anodized Tantalum Anode + 1 Tantalum Fine Wire + 1 Alumina Dust -> 1 Sintered Tantalum Contact | 12s");
  recipe("2 Chromia Reference Paste + 1 Ceramic Tube + 1 Silver Foil -> 1 Chromia Reference Cell | 12s");
}

RECIPE_MODULE(HvControlPartAssemblerRecipes, "assembler", VOLT_MV) {
  recipe("1 Sintered Tantalum Contact + 1 Gold Fine Wire + 1 Molding Compound + 1 Lead Frame -> 1 Tantalum Sense Element | 10s");
  recipe("1 Small Steel Gear + 1 Chromium Rod + 2 Copper Fine Wire -> 1 Servo Armature | 8s");
  recipe("1 Servo Armature + 2 Ferrite Core + 2 Steel Bolt + 1 Molding Compound -> 1 Ferrite Servo Assembly | 10s");
}

RECIPE_MODULE(HvScienceRecipes, "researcher", VOLT_MV) {
  recipe("1 MV Science + 3 MV Circuit + 2 Tantalum Sense Element + 1 Chromia Reference Cell + 2 Ferrite Servo Assembly -> 1 HV Science | 120s");
}
