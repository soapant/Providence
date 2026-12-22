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
  const char *row1;
  const char *row2;
  const char *row3;
} ComponentCraftRelation;

static const ComponentCraftRelation componentCraftRelations[] = {
    {"plate", "ingot", 4, 1, "tool:hammer", "II.", "IIT", "..."},
    {"rod", "ingot", 2, 1, "tool:file", "IIT", "...", "..."},
    {"rod_long", "rod", 2, 1, "tool:file", "IIT", "...", "..."},
    {"ring", "ingot", 2, 1, "tool:hammer", "I..", "IT.", "..."},
    {"bolt", "ingot", 1, 2, "tool:file", "I..", ".T.", "..."},
    {"rotor", "ingot", 4, 1, "tool:hammer", ".I.", "ITI", ".I."},
    {"gear", "ingot", 4, 1, "tool:file", ".I.", "ITI", ".I."},
    {"gear_small", "ingot", 2, 1, "tool:file", "I..", "I..", "T.."},
    {"pipe", "plate", 4, 1, "tool:hammer", "II.", "IIT", "..."},
    {"foil", "plate", 1, 1, "tool:hammer", "I..", ".T.", "..."},
    {"spring", "rod", 3, 1, "tool:file", "II.", ".I.", "T.."},
};

static const int wireBundleCounts[] = {2, 4, 8, 16, 32, 64};

typedef struct {
  int bundle;
  int perCell;
  const char *row1;
  const char *row2;
  const char *row3;
} WireBundleShape;

static const WireBundleShape wireBundleShapes[] = {
    {2, 2, "W..", "...", "..."},   {4, 2, "WW.", "...", "..."},
    {8, 2, "WW.", "WW.", "..."},   {16, 4, "WWW", "W..", "..."},
    {32, 16, "W..", "W..", "..."}, {64, 8, "WWW", "W.W", "WWW"},
};

static void ComponentCraftingMaterialRecipes(const MaterialData *mat,
                                             void *user) {
  (void)user;
  for (size_t r = 0; r < sizeof(componentCraftRelations) /
                             sizeof(componentCraftRelations[0]);
       r++) {
    const ComponentCraftRelation *rel = &componentCraftRelations[r];
    char *inName = Material_FormName(rel->inForm, mat->name);
    char *outName = Material_FormName(rel->outForm, mat->name);
    char outBuf[256], inKey[256], toolKey[256];
    snprintf(outBuf, sizeof(outBuf), "%d %s", rel->outCount, outName);
    snprintf(inKey, sizeof(inKey), "I=%s", inName);
    snprintf(toolKey, sizeof(toolKey), "T=~1 %s", rel->toolTag);
    shaped(outBuf, rel->row1, rel->row2, rel->row3, inKey, toolKey);
  }

  char wire1x[192];
  snprintf(wire1x, sizeof(wire1x), "%s 1x Wire", mat->displayName);
  char inKey[256], toolKey[64], wireOut[256];
  snprintf(inKey, sizeof(inKey), "I=%s", Material_FormName("ingot", mat->name));
  snprintf(toolKey, sizeof(toolKey), "T=~1 tool:wire_cutter");
  snprintf(wireOut, sizeof(wireOut), "1 %s", wire1x);
  shaped(wireOut, "IT.", "...", "...", inKey, toolKey);

  for (size_t w = 0;
       w < sizeof(wireBundleShapes) / sizeof(wireBundleShapes[0]); w++) {
    const WireBundleShape *shape = &wireBundleShapes[w];
    char outBuf[256], wireKey[256];
    snprintf(outBuf, sizeof(outBuf), "1 %s %dx Wire", mat->displayName,
             shape->bundle);
    snprintf(wireKey, sizeof(wireKey), "W=%d %s", shape->perCell, wire1x);
    shaped(outBuf, shape->row1, shape->row2, shape->row3, wireKey);
  }

  for (size_t w = 0;
       w + 1 < sizeof(wireBundleCounts) / sizeof(wireBundleCounts[0]); w++) {
    int n = wireBundleCounts[w];
    int n2 = wireBundleCounts[w + 1];
    char wireNx[192], wireN2x[192], outBuf[256], wireKey[256];
    snprintf(wireNx, sizeof(wireNx), "%s %dx Wire", mat->displayName, n);
    snprintf(wireN2x, sizeof(wireN2x), "%s %dx Wire", mat->displayName, n2);
    snprintf(outBuf, sizeof(outBuf), "1 %s", wireN2x);
    snprintf(wireKey, sizeof(wireKey), "W=%d %s", n, wireNx);
    shaped(outBuf, "WW.", "...", "...", wireKey);
  }

  for (size_t w = 0;
       w < sizeof(wireBundleCounts) / sizeof(wireBundleCounts[0]); w++) {
    int n = wireBundleCounts[w];
    int half = n / 2;
    char wireNx[192], wireHalf[192], outBuf[256], wireKey[256];
    snprintf(wireNx, sizeof(wireNx), "%s %dx Wire", mat->displayName, n);
    if (half == 1)
      snprintf(wireHalf, sizeof(wireHalf), "%s", wire1x);
    else
      snprintf(wireHalf, sizeof(wireHalf), "%s %dx Wire", mat->displayName,
               half);
    snprintf(outBuf, sizeof(outBuf), "2 %s", wireHalf);
    snprintf(wireKey, sizeof(wireKey), "W=1 %s", wireNx);
    shaped(outBuf, "W..", "...", "...", wireKey);
  }
}

RECIPE_MODULE(ComponentCraftingRecipes, "crafting_table", VOLT_ULV) {
  Recipes_ForEachMaterialDo(MAT_FILTER_ALL, ComponentCraftingMaterialRecipes,
                            NULL);
  shaped("1 O Ring", "RR.", ".T.", "...", "R=Rubber", "T=~1 tool:hammer");
  shaped("1 Steel Linear Guide", "RRF", "...", "...", "R=Steel Rod",
         "F=~1 tool:file");
  shaped("1 Cast Iron Headstock", "I..", "I..", ".T.", "I=Cast Iron Ingot",
         "T=~1 tool:hammer");
  shaped("1 Cast Iron Housing", "II.", ".T.", "...", "I=Cast Iron Ingot",
         "T=~1 tool:hammer");
  shaped("1 Molded Housing", "CC.", "CCT", "...", "C=Molding Compound",
         "T=~1 tool:hammer");
  shaped("1 Extruder Mold Gear", "PIP", ".T.", "PI.", "P=Steel Plate",
         "I=Steel Ingot", "T=~1 tool:hammer");
  shaped("1 Extruder Mold Small Gear", "PPP", "ITI", "...", "P=Steel Plate",
         "I=Steel Ingot", "T=~1 tool:hammer");
  shaped("1 Extruder Mold Rotor", ".P.", "ITI", "PP.", "P=Steel Plate",
         "I=Steel Ingot", "T=~1 tool:hammer");
  shaped("1 Pressure Sensor", "GRG", "RT.", ".R.", "G=Glass", "R=Steel Rod",
         "T=~1 tool:hammer");
  shaped("1 Copper Clad Laminate", "CE.", "EC.", ".T.", "C=Copper Plate",
         "E=Resin", "T=~1 tool:hammer");
  shaped("1 Cotter Pin", "RRR", ".T.", "...", "R=Steel Rod",
         "T=~1 tool:hammer");
  shaped("1 Plain Bushing", "PP.", ".T.", "...", "P=Tin Pipe",
         "T=~1 tool:hammer");
}

RECIPE_MODULE(SiliconReductionRecipes, "reduction_furnace", VOLT_LV) {
  recipe("2 Silica Dust + 2 Carbon Dust -> 1 Silicon Dust + "
         "1000 mB carbon_monoxide | 10s");
}

RECIPE_MODULE(SiliconCrystalRecipes, "crystal_puller", VOLT_LV) {
  recipe("1 Silicon Ingot + 100 mB lubricant -> 2 Silicon Boule | 20s");
}

RECIPE_MODULE(SiliconWaferRecipes, "wafer_saw", VOLT_LV) {
  recipe("1 Silicon Boule + 100 mB lubricant -> 16 Silicon Wafer | 10s");
}

RECIPE_MODULE(SiliconLithographyRecipes, "lithography_machine", VOLT_LV) {
  recipe("1 Silicon Wafer + 100 mB Photoresist -> "
         "1 Patterned Silicon Wafer | 5s");
}
