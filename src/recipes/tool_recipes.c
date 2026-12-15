#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

static void ToolMaterial(const MaterialData *mat) {
  char ingot[128], plate[128], rod[128];
  Material_FormName(ingot, sizeof(ingot), "ingot", mat->name);
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(rod, sizeof(rod), "rod", mat->name);
  const char *display =
      mat->displayName[0] != '\0' ? mat->displayName : mat->name;
  int tier = Recipe_MaterialTier(mat);
  char ing[512];
  snprintf(ing, sizeof(ing), "6 %s + 1 Stick", ingot);
  Recipe_AddTieredAt(tier, "%s -> 1 %s Hammer", ing, display);
  snprintf(ing, sizeof(ing), "2 %s + 1 Stick", plate);
  Recipe_AddTieredAt(tier, "%s -> 1 %s File", ing, display);
  snprintf(ing, sizeof(ing), "2 %s + 2 %s + 2 Stick", plate, rod);
  Recipe_AddTieredAt(tier, "%s -> 1 %s Wire Cutter", ing, display);
  snprintf(ing, sizeof(ing), "2 %s + 1 %s + 1 Stick", plate, rod);
  Recipe_AddTieredAt(tier, "%s -> 1 %s Saw", ing, display);
  snprintf(ing, sizeof(ing), "6 %s + ~1 tool:hammer", plate);
  Recipe_AddTieredAt(tier, "%s -> 1 %s Wrench", ing, display);
  snprintf(ing, sizeof(ing), "5 %s + ~1 tool:hammer", plate);
  Recipe_AddTieredAt(tier, "%s -> 1 %s Mortar", ing, display);
  snprintf(ing, sizeof(ing), "1 %s + 1 Stick", plate);
  Recipe_AddTieredAt(tier, "%s -> 1 %s Knife", ing, display);
}

RECIPE_MODULE(ToolRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(ToolMaterial);
  recipe("3 Raw Tin Ore + ~1 tool:hammer -> 1 Tin Dust");
}
