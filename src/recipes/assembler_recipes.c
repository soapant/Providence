#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(AssemblerRecipes, "assembler", VOLT_ULV) {
  recipe("2 O Ring + 1 Steel Ring + 900mB Molten Glass + 100mB formic acid + "
         "100mB Lubricant -> 3 Flask | 10s");
  recipe("1 Circuit Board + 2 Resistor + 2 Capacitor + 2 Solder 1x Wire + "
         "100mB molten_solder -> 1 voltage_circuit");
  recipe("8 Oak Planks -> 1 Chest | mode:8");
  recipe("8 Cobblestone -> 1 Furnace | mode:8");
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++) {
    recipe_tier(t, "8 material_plate -> 1 voltage_machine_casing | mode:8");
    recipe_tier(t,
                "1 voltage_machine_casing + 4 material_bolt + 2 material_plate "
                "+ 4 material_screw -> 1 voltage_machine_hull");
  }
}
