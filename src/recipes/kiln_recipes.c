#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(KilnRecipes, "kiln", VOLT_ULV) {
  recipe("1 Unfired Ceramic Tile -> 1 Ceramic Tiles | 10s");
  recipe("1 Unfired Ceramic Tube -> 1 Ceramic Tube | 10s");
  recipe("2 Kaolin Dust + 1 Silica Dust + 1 Alumina Dust -> 1 Ceramic Fibre "
         "Insulation | 15s");
  recipe("1 Sand + 1 Soda Ash Dust + 1 Limestone Dust -> 1 Glass | 10s");
  recipe("6 Resin + 3 Charcoal Dust -> 1 Rubber | 20s");
}

RECIPE_MODULE(KilnRecipesLV, "kiln", VOLT_LV) {
  recipe("1 Lime Mud -> 1 Quicklime Dust + 250 mB Carbon Dioxide | 15s");
  recipe("1 Iron Hydroxide Dust -> 1 Hematite Dust + 500 mB Steam | 10s");
  recipe("1 Aluminium Hydroxide Dust -> 1 Alumina Dust + 500 mB Steam | 10s");
  recipe("1 Magnesium Hydroxide Dust -> 1 Magnesia Dust + 500 mB Steam | 10s");
  recipe("1 Brucite Dust -> 1 Magnesia Dust + 500 mB Steam | 10s");
  recipe("1 Calcite Dust -> 1 Quicklime Dust + 1000 mB Carbon Dioxide | 10s");
  recipe("1 Jarosite Dust -> 1 Hematite Dust + 1000 mB Sulfur Dioxide | 10s");
}

RECIPE_MODULE(KilnRecipesMV, "kiln", VOLT_MV) {
  recipe(
      "5 Alumina Dust + 1 Silica Dust + 500mb Water -> 1 Ceramic Tube | 10s");
  recipe("4 Alumina Dust + 2 Silica Dust + 1 Calcite Dust + 500mb Water -> 1 "
         "Ceramic Tiles | 10s");
  recipe("2 Chromia Reference Paste + 1 Silica Dust -> 2 Chromia Reference "
         "Pellet | 8s");
  recipe("2 Chromia Reference Pellet + 1 Alumina Dust -> 1 Chromia Reference "
         "Plate | 10s");
  recipe("1 Chromia Reference Plate + 1 Silver Foil -> 1 Chromia Sensor Plate "
         "| 10s");
  recipe("1 Anodized Tantalum Anode + 1 Tantalum Fine Wire + 1 Alumina Dust -> "
         "1 Sintered Tantalum Contact | 12s");
  recipe("1 Chromia Sensor Plate + 1 Ceramic Tube + 1 Molding Compound -> 1 "
         "Chromia Reference Cell | 12s");
}
