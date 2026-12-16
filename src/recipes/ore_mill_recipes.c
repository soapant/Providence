#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(OreMillRecipes, "ore_mill", VOLT_ULV) {
  recipe("1 Cobblestone -> 1 Crushed Stone | 10s");
  recipe("1 Oak Log -> 1 Wood Dust | 3s");
  recipe("1 Crushed Stone -> 1 Stone Dust + 1 Stone Dust @50% + 1 Granite "
         "Dust @20% + 1 Basalt Dust @20% + 1 Limestone Dust @25% | 30s");

  recipe("10 Stone Dust -> 2 Alumina Dust + 6 Silica Dust + 1 Iron Oxide Dust "
         "@75% + 1 Quicklime Dust @50% + 1 Magnesia Dust @35% + 1 Potash Dust "
         "@25% | 40s");

  recipe("20 Stone Dust -> 12 Tailings Dust + 2 Quartz Dust @80% + 1 Raw Iron "
         "Ore @40% + 1 Raw Aluminium Ore @30% + 1 Raw Titanium Ore @10% + 1 "
         "Raw Copper Ore @5% | 170s");

  recipe(
      "10 Granite Dust -> 7 Silica Dust + 2 Alumina Dust + 1 Potash Dust @60% "
      "+ 1 Soda Ash Dust @40% + 1 Raw Tin Ore @8% + 1 Lithium Dust @3% | 170s");

  recipe("10 Basalt Dust -> 5 Silica Dust + 2 Iron Oxide Dust + 1 Magnesia "
         "Dust @80% + 1 Quicklime Dust @70% + 1 Raw Titanium Ore @15% + 1 Raw "
         "Copper Ore @10% | 170s");

  recipe("10 Limestone Dust -> 7 Calcite Dust + 2 Magnesia Dust @60% + 1 "
         "Silica Dust @50% + 1 Raw Lead Ore @6% + 1 Raw Zinc Ore @6% | 170s");
}
