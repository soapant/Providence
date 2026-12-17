#include "recipes.h"
#include "module_init.h"

static void RelationCrafting(const MaterialData *mat) {
  char ingot[192], dust[192], fine_wire[192];
  Material_FormName(ingot, sizeof(ingot), "ingot", mat->name);
  Material_FormName(dust, sizeof(dust), "dust", mat->name);
  Material_FormName(fine_wire, sizeof(fine_wire), "fine_wire", mat->name);
  shaped(TextFormat("1 %s", dust), "..C", ".T.", "...",
         TextFormat("C=%s", ingot), "T=~1 tool:hammer");
  shaped(TextFormat("2 %s", fine_wire), "...", "CTC", "...",
         TextFormat("C=%s", ingot), "T=~1 tool:wire_cutter");
}

RECIPE_MODULE(CraftingTableRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationCrafting);
  recipe("8 Oak Planks -> 1 Chest");
  recipe("3 Oak Planks + 2 Stick -> 1 Wooden Pickaxe");
  recipe("3 Cobblestone + 2 Stick -> 1 Stone Pickaxe");
  recipe("1 Oak Planks -> 2 Stick");
  recipe("4 Oak Planks + ~1 tool:hammer -> 1 Dowel Pin");
  shaped("1 Furnace", "CCC", "C.C", "CCC", "C=Cobblestone");
  recipe("6 Iron Dust + 2 Coal Dust -> 1 Steel Dust");
  recipe("4 Iron Dust + 2 Carbon Dust -> 1 Cast Iron Dust");
  recipe("4 Tin Dust + 2 Lead Dust -> 1 Solder Dust");
  recipe("2 Oak Log + ~1 tool:mortar -> 1 Wood Dust");
  recipe("5 Coal Dust + 2 Resin -> 1 Grease");
  shaped("1 Steel Retainer", "O.O", ".T.", "O.O", "O=Steel Ingot",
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
  recipe("2 Wood Dust + ~1 tool:mortar -> 1 Resin");
  recipe("12 Resin + 6 Charcoal Dust -> 1 Rubber");
  recipe("8 Copper 2x Wire + 1 Resin -> 1 Circuit Board");
  recipe("1 Circuit Board + 2 Resistor + 2 Capacitor + 6 Solder 1x Wire -> 1 "
         "ULV Circuit");
  recipe("2 Steel Ingot + 2 Steel Rod -> 1 Solid Core");
  recipe("2 Solid Core + 1 Circuit Board -> 1 SMC Core");
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    const VoltageTierDef *td = VoltageTier_Get(t);
    if (td != NULL) {
      char plateName[192], outBuf[256], keyBuf[256];
      Material_FormName(plateName, sizeof(plateName), "plate",
                        td->ingotMaterial);
      snprintf(outBuf, sizeof(outBuf), "1 %s Machine Casing",
               VoltageTier_Name(t));
      snprintf(keyBuf, sizeof(keyBuf), "P=%s", plateName);
      Recipes_SetContext("crafting_table", t);
      shaped(outBuf, "PPP", "P.P", "PPP", keyBuf);
      Recipes_SetContext("crafting_table", VOLT_ULV);
    }
    recipe_tier(t,
                "1 voltage_machine_casing + 4 material_bolt + 2 material_plate "
                "+ 4 material_screw -> 1 voltage_machine_hull");
  }
}
