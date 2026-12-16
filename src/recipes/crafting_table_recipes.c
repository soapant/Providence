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
  recipe("2 Oak Log + ~1 tool:mortar -> 1 Wood Dust");
  shaped("1 Coal Dust", "O..", ".T.", "...", "O=Raw Coal Ore",
         "T=~1 tool:hammer");
  shaped("1 Iron Dust", "O..", ".T.", "...", "O=Raw Iron Ore",
         "T=~1 tool:hammer");
  shaped("1 Lead Dust", "O..", ".T.", "...", "O=Raw Lead Ore",
         "T=~1 tool:hammer");
  shaped("1 Carbon Dust", "O..", ".T.", "...", "O=Raw Carbon Ore",
         "T=~1 tool:hammer");
  recipe("2 Wood Dust + ~1 tool:mortar -> 1 Resin");
  recipe("8 Copper 2x Wire + 1 Resin -> 1 Circuit Board");
  recipe("1 Circuit Board + 2 Resistor + 2 Capacitor + 6 Solder 1x Wire -> 1 ULV Circuit");
  recipe("2 Steel Ingot + 2 Steel Rod -> 1 Solid Core");
  recipe("2 Solid Core + 1 Circuit Board -> 1 SMC Core");
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "8 material_plate -> 1 voltage_machine_casing");
    recipe_tier(t,
                "1 voltage_machine_casing + 4 material_bolt + 2 material_plate "
                "+ 4 material_screw -> 1 voltage_machine_hull");
  }
}
