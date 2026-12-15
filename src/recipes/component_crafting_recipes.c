#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <stdio.h>

typedef struct {
  const char *outForm;
  const char *inForm;
  int inCount;
  int outCount;
  const char *toolTag;
} ComponentCraftRelation;

static const ComponentCraftRelation componentCraftRelations[] = {
    {"plate", "ingot", 4, 1, "tool:hammer"},
    {"rod", "ingot", 2, 1, "tool:file"},
    {"ring", "ingot", 2, 1, "tool:hammer"},
    {"bolt", "ingot", 1, 2, "tool:file"},
    {"rotor", "ingot", 4, 1, "tool:hammer"},
    {"gear", "ingot", 4, 1, "tool:file"},
    {"gear_small", "ingot", 2, 1, "tool:file"},
    {"pipe", "plate", 4, 1, "tool:hammer"},
};

static const int wireBundleCounts[] = {2, 4, 8, 16, 32, 64};

static void ComponentCraftMaterial(const MaterialData *mat) {
  char inName[192], outName[192], buf[512];
  for (size_t r = 0;
       r < sizeof(componentCraftRelations) / sizeof(componentCraftRelations[0]);
       r++) {
    const ComponentCraftRelation *rel = &componentCraftRelations[r];
    Material_FormName(inName, sizeof(inName), rel->inForm, mat->name);
    Material_FormName(outName, sizeof(outName), rel->outForm, mat->name);
    snprintf(buf, sizeof(buf), "~1 %s + %d %s -> %d %s", rel->toolTag,
             rel->inCount, inName, rel->outCount, outName);
    recipe(buf);
  }

  Material_FormName(inName, sizeof(inName), "ingot", mat->name);
  char wire1x[192];
  snprintf(wire1x, sizeof(wire1x), "%s 1x Wire", mat->displayName);
  snprintf(buf, sizeof(buf), "~1 tool:wire_cutter + 1 %s -> 1 %s",
           inName, wire1x);
  recipe(buf);

  for (size_t w = 0; w < sizeof(wireBundleCounts) / sizeof(wireBundleCounts[0]);
       w++) {
    int n = wireBundleCounts[w];
    char wireNx[192];
    snprintf(wireNx, sizeof(wireNx), "%s %dx Wire", mat->displayName, n);
    snprintf(buf, sizeof(buf), "%d %s -> 1 %s", n, wire1x, wireNx);
    recipe(buf);
  }
}

RECIPE_MODULE(ComponentCraftingRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(ComponentCraftMaterial);
  recipe("~1 tool:hammer + 2 Rubber -> 1 O Ring");
  recipe("~1 tool:hammer + 1 Raw Coal Ore -> 1 Coal Dust");
  recipe("~1 tool:file + 2 Steel Rod -> 1 Steel Linear Guide");
  recipe("~1 tool:hammer + 2 Cast Iron Ingot -> 1 Cast Iron Headstock");
  recipe("~1 tool:hammer + 2 Cast Iron Ingot -> 1 Cast Iron Housing");
  recipe("~1 tool:hammer + 4 Molding Compound -> 1 Molded Housing");
  recipe("~1 tool:hammer + 3 Steel Plate + 2 Steel Ingot -> "
         "1 Extruder Mold Gear");
  recipe("~1 tool:hammer + 3 Steel Plate + 2 Steel Ingot -> "
         "1 Extruder Mold Small Gear");
  recipe("~1 tool:hammer + 3 Steel Plate + 2 Steel Ingot -> "
         "1 Extruder Mold Rotor");
  recipe("~1 tool:hammer + 3 Steel Rod + 2 Glass -> 1 Pressure Sensor");
  recipe("~1 tool:hammer + 2 Copper Plate + 2 Resin -> "
         "1 Copper Clad Laminate");
  recipe("3 Steel Rod + ~1 tool:hammer -> 1 Cotter Pin");
  recipe("2 Tin Pipe + ~1 tool:hammer -> 1 Plain Bushing");
}
