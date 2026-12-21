#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(CrusherMillRecipes, "crusher", VOLT_ULV) {
  recipe("1 Cobblestone -> 1 Crushed Stone | 10s");
  recipe("1 Oak Log -> 1 Wood Dust | 3s");

  recipe("1 Crushed Stone -> 1 Stone Dust + 1 Stone Dust @50% + 1 Granite "
         "Dust @20% + 1 Basalt Dust @20% + 1 Limestone Dust @25% | 30s");

  recipe("20 Stone Dust -> 2 Alumina Dust + 6 Silica Dust + 1 Iron Oxide Dust "
         "@75% + 1 Calcite Dust @50% + 1 Magnesia Dust @35% + 1 Kaolin Dust "
         "@25% | 60s");

  recipe("10 Stone Dust -> 5 Tailings Dust @50% | mode:1 | 40s");

  recipe(
      "10 Granite Dust -> 7 Silica Dust + 2 Alumina Dust + 1 Potash Dust @60% "
      "+ 1 Feldspar Dust @40% + 1 Lithium Ore @3% | 170s");

  recipe("10 Basalt Dust -> 5 Silica Dust + 2 Iron Oxide Dust + 1 Magnesia "
         "Dust @80% + 1 Calcite Dust @70% | 170s");

  recipe("10 Limestone Dust -> 7 Calcite Dust + 2 Magnesia Dust @60% + 1 "
         "Silica Dust @50% @6% | 170s");
}

RECIPE_MODULE(SilicateCrushRecipes, "crusher", VOLT_LV) {
  recipe("10 Granite Dust -> 4 Silicate Rock Dust | mode:3 | 40s");
}

RECIPE_MODULE(SilicateLiberationRecipes, "ore_mill", VOLT_LV) {
  recipe("1 Silicate Rock Dust -> 1 Liberated Sand Dust + 1 Quartz Dust @35% "
         "+ 1 Feldspar Dust @30% + 1 Kaolin Dust @15% + 1 Illite Dust @10% + "
         "1 Chlorite Dust @10% | 20s");
}

RECIPE_MODULE(TailingsReprocessRecipes, "crusher", VOLT_ULV) {
  recipe("1 Tailings Dust -> 1 Silica Dust @30% + 1 Pyrite Dust @25% + "
         "1 Ilmenite Dust @10% + 1 Monazite Dust @5% + "
         "1 Wolframite Dust @3% + 1 Gold Dust @1% + 1 Silver Dust @1% | "
         "mode:2 | 20s");
}
