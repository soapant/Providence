#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include <stdio.h>

static void ScrewLatheMaterial(const MaterialData *mat) {
  char bolt[128], screw[128], buf[512];
  Material_FormName(bolt, sizeof(bolt), "bolt", mat->name);
  Material_FormName(screw, sizeof(screw), "screw", mat->name);
  snprintf(buf, sizeof(buf), "2 %s -> 1 %s", bolt, screw);
  int tier = Material_VoltageTierIndex(mat);
  if (tier < 0) {
    const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
    tier = td != NULL ? (int)td->tier : 0;
  }
  recipe_tier_scoped((VoltageTier)tier, (VoltageTier)tier, buf);
}

static void WasherLatheMaterial(const MaterialData *mat) {
  char plate[128], washer[128], buf[512];
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(washer, sizeof(washer), "washer", mat->name);
  snprintf(buf, sizeof(buf), "1 %s -> 2 %s", plate, washer);
  int tier = Material_VoltageTierIndex(mat);
  if (tier < 0) {
    const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
    tier = td != NULL ? (int)td->tier : 0;
  }
  recipe_tier_scoped((VoltageTier)tier, (VoltageTier)tier, buf);
}

RECIPE_MODULE(LatheRelationRecipes, "lathe", VOLT_LV) {
  MaterialData_ForEachMaterial(ScrewLatheMaterial);
  MaterialData_ForEachMaterial(WasherLatheMaterial);
  for (VoltageTier t = VOLT_LV; t <= VOLT_MAX; t++)
    recipe_tier(t, "1 material_rod -> 2 material_pin");
  recipe("1 Cast Iron Ingot -> 1 Tailstock");
  recipe("1 Steel Rod -> 1 Steel Shaft");
  recipe("1 Steel Rod -> 1 Steel Leadscrew");
  recipe("1 Steel Rod -> 1 Steel Linear Guide");
  recipe("1 Cast Iron Ingot -> 1 Cast Iron Headstock");
  recipe("1 Steel Ingot -> 1 Steel Lathe Chuck");
  recipe("1 Copper Rod -> 2 Contact Tip");
  recipe("1 Copper Rod -> 2 Contact Pin");
  recipe("1 Oak Planks -> 2 Dowel Pin");
}
