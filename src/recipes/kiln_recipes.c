#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(KilnRecipes, "kiln", VOLT_ULV) {
  recipe("1 Unfired Ceramic Tile -> 1 Ceramic Tiles");
  recipe("1 Unfired Ceramic Tube -> 1 Ceramic Tube");
}
