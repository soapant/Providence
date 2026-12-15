#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(KilnRecipes, "kiln", VOLT_ULV) {
    recipe("1 Unfired Ceramic Tile -> 1 Ceramic Tiles | 10s");
    recipe("1 Unfired Ceramic Tube -> 1 Ceramic Tube | 10s");
    recipe("2 Kaolin Dust + 1 Silica Dust + 1 Alumina Dust -> 1 Ceramic Fibre Insulation | 15s");
    recipe("1 Sand + 1 Soda Ash Dust + 1 Limestone Dust -> 1 Glass | 10s");
    recipe("6 Resin + 3 Charcoal Dust -> 1 Rubber | 20s");
}

RECIPE_MODULE(KilnRecipesLV, "kiln", VOLT_LV) {
    recipe("1 Lime Mud -> 1 Quicklime Dust + 250 mB Carbon Dioxide | 15s");
}
