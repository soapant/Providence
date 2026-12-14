#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(AlloySmelterRecipes, "alloy_smelter", VOLT_ULV) {
  recipe("1 Iron Ingot + 1 Carbon Dust -> 1 Steel Ingot");
  recipe("1 Iron Ingot + 2 Carbon Dust -> 1 Cast Iron Ingot");
  recipe("1 Tin Ingot + 1 Lead Ingot -> 1 Solder Ingot");
}
