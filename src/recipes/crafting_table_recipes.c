#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(CraftingTableRecipes, "crafting_table", VOLT_ULV) {
  recipe("8 Oak Planks -> 1 Chest");
  recipe("3 Oak Planks + 2 Stick -> 1 Wooden Pickaxe");
  recipe("3 Cobblestone + 2 Stick -> 1 Stone Pickaxe");
  recipe("1 Oak Planks -> 2 Stick");
  recipe("8 Cobblestone -> 1 Furnace");
  recipe("6 Iron Dust + 2 Coal Dust -> 1 Steel Dust");
  recipe("4 Tin Dust + 2 Lead Dust -> 1 Solder Dust");
  recipe("8 Copper 2x Wire + 1 Resin -> 1 Circuit Board");
  recipe("1 Circuit Board + 2 Resistor + 2 Capacitor + 6 Solder 1x Wire -> 1 ULV Circuit");
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "8 material_plate -> 1 voltage_machine_casing");
    recipe_tier(t,
                "1 voltage_machine_casing + 4 material_bolt + 2 material_plate "
                "+ 4 material_screw -> 1 voltage_machine_hull");
  }
}
