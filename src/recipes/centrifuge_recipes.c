#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(CentrifugeRecycling, "centrifuge", VOLT_LV) {
  recipe("15 Tailings Dust -> 5 Coal Dust + 1 Raw Copper Ore + 1 Raw Tin Ore");
  recipe("15 Tailings Dust -> 5 Coal Dust + 2 Rich Dust | mode:2");
  recipe("25 Rich Dust -> 2 Iron Oxide Dust + 3 Chromite Sand Dust");
  recipe("2 Soot Dust -> 1 Raw Iron Ore @20% + 1 Raw Copper Ore @20% + 1 Ash "
         "Dust @30% + 1 Raw Tin Ore @10% + 1 Raw Zinc Ore @10% + 1 Raw "
         "Lead Ore @10% | 80s");
  recipe("4 Coke Dust -> 2 Carbon Dust + 1 Ash Dust");
  recipe("10 Soot Dust -> 10 Raw Iron Ore | 30s | mode:1");
  recipe("10 Soot Dust -> 8 Raw Copper Ore | 30s | mode:2");
  recipe("10 Soot Dust -> 8 Raw Zinc Ore | 30s | mode:3");
  recipe("10 Soot Dust -> 8 Raw Lead Ore | 30s | mode:4");
  recipe("10 Soot Dust -> 10 Raw Tin Ore | 30s | mode:5");

  recipe("10 Soot Dust -> 1 Gold Dust @5% | 30s | mode:6");
  recipe("10 Soot Dust -> 1 Silver Dust @3% | 30s | mode:7");
}
