#include "recipes.h"
#include "module_init.h"

static void CraftingTableMaterialRecipes(const MaterialData *mat, void *user) {
  (void)user;
  shaped(TextFormat("1 %s", Material_FormName("dust", mat->name)), "..C", ".T.",
         "...", TextFormat("C=%s", Material_FormName("ingot", mat->name)),
         "T=~1 tool:hammer");
  shaped(TextFormat("2 %s", Material_FormName("fine_wire", mat->name)), "...",
         "CTC", "...",
         TextFormat("C=%s", Material_FormName("ingot", mat->name)),
         "T=~1 tool:wire_cutter");
}

RECIPE_MODULE(CraftingTableRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterialDo(MAT_FILTER_ALL, CraftingTableMaterialRecipes, NULL);
  recipe("3 Oak Planks + 2 Stick -> 1 Wooden Pickaxe");
  recipe("3 Cobblestone + 2 Stick -> 1 Stone Pickaxe");
  recipe("1 Oak Planks -> 2 Stick");
  recipe("4 Oak Planks + ~1 tool:hammer -> 1 Dowel Pin");
  shaped("1 Furnace", "CCC", "C.C", "CCC", "C=Cobblestone");
  shaped("1 Chest", "CCC", "C.C", "CCC", "C=Oak Planks");
  recipe("6 Iron Dust + 2 Coal Dust -> 1 Steel Dust");
  recipe("4 Iron Dust + 2 Carbon Dust -> 1 Cast Iron Dust");
  recipe("4 Tin Dust + 2 Lead Dust -> 1 Solder Dust");
  recipe("1 Oak Log + ~1 tool:mortar -> 1 Wood Dust");
  recipe("5 Coal Dust + 2 Resin -> 1 Grease");
  shaped("1 Tin Spring", "...", "OTO", "...", "O=Tin Fine Wire",
         "T=~1 tool:wire_cutter");
  shaped("1 Steel Retainer", "O.O", ".T.", "O.O", "O=Steel Ingot",
         "T=~1 tool:hammer");
  shaped("1 Contact Pin", "...", "OTO", "...", "O=Copper Rod",
         "T=~1 tool:hammer");
  shaped("1 Contact Tip", "...", ".T.", "O.O", "O=Copper Rod",
         "T=~1 tool:hammer");
  shaped("1 Steel Ball", "...", "OTO", "...", "O=Steel Ingot",
         "T=~1 tool:hammer");
  shaped("1 Coal Dust", "O..", ".T.", "...", "O=Raw Coal Ore",
         "T=~1 tool:hammer");
  shaped("1 Iron Dust", "O..", ".T.", "...", "O=Raw Iron Ore",
         "T=~1 tool:hammer");
  shaped("1 Lead Dust", "O..", ".T.", "...", "O=Raw Lead Ore",
         "T=~1 tool:hammer");
  shaped("1 Carbon Dust", "O..", ".T.", "...", "O=Raw Carbon Ore",
         "T=~1 tool:hammer");
  shaped("1 Steel Shaft", "...", "NON", ".T.", "O=Steel Ingot", "N=Steel Plate",
         "T=~1 tool:hammer");
  shaped("1 Steel I Beam", "OOO", ".T.", "OOO", "O=Steel Ingot",
         "T=~1 tool:hammer");
  shaped("1 Fluid Cell", "...", "OTO", "OOO", "O=Tin Plate",
         "T=~1 tool:hammer");
  recipe("2 Wood Dust + ~1 tool:mortar -> 1 Resin");
  recipe("5 Coal Dust + ~1 tool:mortar -> 1 Graphite Dust");
  recipe("3 Steel Rod + 2 Lead Ingot + ~1 tool:wire_cutter + ~1 tool:hammer -> "
         "1 Steel Leadscrew");
  recipe("6 Resin + 6 Charcoal Dust -> 1 Rubber");
  recipe("8 Copper 2x Wire + 1 Resin -> 1 Circuit Board");
  recipe("1 Circuit Board + 2 Resistor + 2 Capacitor + 6 Solder 1x Wire -> 1 "
         "ULV Circuit");

  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Advanced Circuit Board + 4 SMD Resistor + "
                     "1 SMD Capacitor + 2 SMD Inductor + 6 Bismuth Fine Wire -> 1 LV Circuit");
  recipe_tier_scoped(VOLT_ULV, VOLT_LV,
                     "1 Advanced Circuit Board + 2 SMD Resistor + "
                     "2 SMD Capacitor + 1 SMD Inductor + 1 SMD Transistor + "
                     "1 SMD Diode -> 2 LV Circuit");
  recipe("3 Steel Plate + 1 Steel Pipe -> 1 Steel Gas Tank");
  recipe("2 Steel Ingot + 2 Steel Rod -> 1 Solid Core");
  recipe("2 Solid Core + 1 Circuit Board -> 1 SMC Core");
  recipe("1 Circuit Board + 2 Tin Case + 3 Steel Plate -> 1 Plc");
  recipe("5 Resin + 2 Silica Dust -> 2 Molding Compound");

  VOLTAGES_FOR_EACH(td) {
    char outBuf[256], keyBuf[256];
    char *plateName = Material_FormName("plate", td->ingotMaterial);
    snprintf(outBuf, sizeof(outBuf), "1 %s Machine Casing",
             VoltageTier_Name(td->tier));
    snprintf(keyBuf, sizeof(keyBuf), "P=%s", plateName);
    Recipes_SetContext("crafting_table", td->tier);
    shaped(outBuf, "PPP", "PTP", "PPP", keyBuf, "T=~1 tool:wrench");
    Recipes_SetContext("crafting_table", VOLT_ULV);
    recipe_tier(td->tier,
                "1 voltage_machine_casing + 4 material_bolt + 2 material_plate "
                "+ 4 material_screw -> 1 voltage_machine_hull");
  }
}

RECIPE_MODULE(LvCraftingTableRecipes, "crafting_table", VOLT_LV) {
  shaped("1 Hologram Projector", "PPP", "GTG", "PPP", "P=Paper", "G=Glass",
         "T=Tin Foil");
  recipe("2 Steel Plate + 2 PVC Sheet + 1 Gasket -> 2 Chemical Casing");
  recipe("4 Chemical Casing + 2 PVC Pipe + 1 Agitator + 1 LV Electric Pump + "
         "1 Level Sensor + 2 Steel Baffles + 1 LV Chemical Reactor -> "
         "1 Large Chemical Reactor");
  recipe("4 ULV Machine Casing + 2 Steel Pipe + 2 LV Electric Pump + "
         "1 LV Miner + 2 Steel Baffles -> 1 Large Miner");
}
