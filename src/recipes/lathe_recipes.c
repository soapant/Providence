#include "recipes.h"
#include "module_init.h"
#include "material_data.h"

static void ScrewLatheMaterial(const MaterialData *mat) {
  char bolt[128], screw[128];
  Material_FormName(bolt, sizeof(bolt), "bolt", mat->name);
  Material_FormName(screw, sizeof(screw), "screw", mat->name);
  Recipe_AddTieredAt(VOLT_ULV, "2 %s -> 1 %s", bolt, screw);
}

static void WasherLatheMaterial(const MaterialData *mat) {
  char plate[128], washer[128];
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(washer, sizeof(washer), "washer", mat->name);
  Recipe_AddTieredAt(VOLT_ULV, "1 %s -> 2 %s", plate, washer);
}

static void LensLatheMaterial(const MaterialData *mat) {
  char plate[128], lens[128];
  Material_FormName(plate, sizeof(plate), "plate", mat->name);
  Material_FormName(lens, sizeof(lens), "lens", mat->name);
  Recipe_AddTieredAt(VOLT_ULV,
                     "1 %s + 100 mB Lubricant -> 1 %s", plate, lens);
}

RECIPE_MODULE(LatheRelationRecipes, "lathe", VOLT_ULV) {
  MaterialData_ForEachMaterial(ScrewLatheMaterial);
  MaterialData_ForEachMaterial(WasherLatheMaterial);
  MaterialData_ForEachMaterial(LensLatheMaterial);
  recipe("1 Steel Rod -> 2 Cotter Pin");
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++)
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
