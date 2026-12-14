#include "recipes.h"
#include "module_init.h"

RECIPE_MODULE(CraftingTableRecipes, "crafting_table", VOLT_ULV) {
    recipe("8 Oak Planks -> 1 Chest");
    recipe("8 material_ingot -> 1 voltage_machine_casing");
}
