#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(KilnRecipes, "kiln", VOLT_ULV) {
  recipe("1 Unfired Ceramic Tile -> 1 Ceramic Tiles");
  recipe("1 Unfired Ceramic Tube -> 1 Ceramic Tube");
  recipe("2 Kaolin Dust + 1 Silica Dust + 1 Alumina Dust -> "
         "1 Ceramic Fibre Insulation");
  recipe("1 Sand + 1 Soda Ash Dust + 1 Limestone Dust -> 1 Glass");
}
