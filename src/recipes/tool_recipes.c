#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

static void ToolMaterialRecipes(const MaterialData *mat, void *user) {
  (void)user;
  char *ingot = Material_FormName("ingot", mat->name);
  char *plate = Material_FormName("plate", mat->name);
  char *rod = Material_FormName("rod", mat->name);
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
  Recipe_AddTieredAt(tier, "1 %s + 2 Stick + ~1 tool:hammer -> 1 %s Saw", ing, display);
  char outBuf[256], keyBuf[256];
  snprintf(keyBuf, sizeof(keyBuf), "P=%s", plate);
  Recipes_SetContext("crafting_table", (VoltageTier)tier);
  snprintf(outBuf, sizeof(outBuf), "1 %s Wrench", display);
  shaped(outBuf, "PPP", "P.P", ".HP", keyBuf, "H=~1 tool:hammer");
  snprintf(outBuf, sizeof(outBuf), "1 %s Mortar", display);
  shaped(outBuf, "P.P", "PPP", ".H.", keyBuf, "H=~1 tool:hammer");
  Recipes_SetContext("crafting_table", VOLT_ULV);
  snprintf(ing, sizeof(ing), "1 %s + 1 Stick", plate);
  Recipe_AddTieredAt(tier, "2 %s + 1 Stick + ~1 tool:file -> 1 %s Knife", ing, display);
}

RECIPE_MODULE(ToolRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterialDo(MAT_FILTER_ALL, ToolMaterialRecipes, NULL);
  recipe("3 Raw Tin Ore + ~1 tool:hammer -> 1 Tin Dust");
}
