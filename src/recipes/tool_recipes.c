#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include <stdio.h>

static void AddToolRecipe(int tier, const char *ingredients,
                          const char *display, const char *toolName) {
  char buf[1024];
  snprintf(buf, sizeof(buf), "%s -> 1 %s %s", ingredients, display, toolName);
  recipe_tier_scoped((VoltageTier)tier, (VoltageTier)tier, buf);
}

static void ToolMaterial(const MaterialData *mat) {
  char ingot[128], plate[128], rod[128];
  Material_FormName(ingot, sizeof(ingot), "ingot", mat->name);
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(rod, sizeof(rod), "rod", mat->name);
  const char *display =
      mat->displayName[0] != '\0' ? mat->displayName : mat->name;
  int tier = Material_VoltageTierIndex(mat);
  if (tier < 0) {
    const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
    tier = td != NULL ? (int)td->tier : 0;
  }
  char ing[512];
  snprintf(ing, sizeof(ing), "6 %s + 1 Stick", ingot);
  AddToolRecipe(tier, ing, display, "Hammer");
  snprintf(ing, sizeof(ing), "2 %s + 1 Stick", plate);
  AddToolRecipe(tier, ing, display, "File");
  snprintf(ing, sizeof(ing), "2 %s + 2 %s + 2 Stick", plate, rod);
  AddToolRecipe(tier, ing, display, "Wire Cutter");
  snprintf(ing, sizeof(ing), "2 %s + 1 %s + 1 Stick", plate, rod);
  AddToolRecipe(tier, ing, display, "Saw");
  snprintf(ing, sizeof(ing), "6 %s + ~1 tool:hammer", plate);
  AddToolRecipe(tier, ing, display, "Wrench");
  snprintf(ing, sizeof(ing), "5 %s + ~1 tool:hammer", plate);
  AddToolRecipe(tier, ing, display, "Mortar");
  snprintf(ing, sizeof(ing), "1 %s + 1 Stick", plate);
  AddToolRecipe(tier, ing, display, "Knife");
}

RECIPE_MODULE(ToolRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(ToolMaterial);
}
