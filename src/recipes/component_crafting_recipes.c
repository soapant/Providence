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
    {"ring", "ingot", 2, 1, "tool:hammer", "I..", "IT.", "..."},
    {"bolt", "ingot", 1, 2, "tool:file", "I..", ".T.", "..."},
    {"rotor", "ingot", 4, 1, "tool:hammer", ".I.", "ITI", ".I."},
    {"gear", "ingot", 4, 1, "tool:file", ".I.", "ITI", ".I."},
    {"gear_small", "ingot", 2, 1, "tool:file", "I..", "I..", "T.."},
    {"pipe", "plate", 4, 1, "tool:hammer", "II.", "IIT", "..."},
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
    char outBuf[256], inKey[256], toolKey[256];
    snprintf(outBuf, sizeof(outBuf), "%d %s", rel->outCount, outName);
    snprintf(inKey, sizeof(inKey), "I=%s", inName);
    snprintf(toolKey, sizeof(toolKey), "T=~1 %s", rel->toolTag);
    shaped(outBuf, rel->row1, rel->row2, rel->row3, inKey, toolKey);
  }

  Material_FormName(inName, sizeof(inName), "ingot", mat->name);
  char wire1x[192];
  snprintf(wire1x, sizeof(wire1x), "%s 1x Wire", mat->displayName);
  snprintf(buf, sizeof(buf), "~1 tool:wire_cutter + 1 %s -> 1 %s", inName,
           wire1x);
  recipe(buf);

  for (size_t w = 0; w < sizeof(wireBundleCounts) / sizeof(wireBundleCounts[0]);
       w++) {
    int n = wireBundleCounts[w];
    char wireNx[192];
    snprintf(wireNx, sizeof(wireNx), "%s %dx Wire", mat->displayName, n);
    snprintf(buf, sizeof(buf), "%d %s -> 1 %s", n, wire1x, wireNx);
    recipe(buf);
  }

  for (size_t w = 0;
       w + 1 < sizeof(wireBundleCounts) / sizeof(wireBundleCounts[0]); w++) {
    int n = wireBundleCounts[w];
    int n2 = wireBundleCounts[w + 1];
    char wireNx[192], wireN2x[192];
    snprintf(wireNx, sizeof(wireNx), "%s %dx Wire", mat->displayName, n);
    snprintf(wireN2x, sizeof(wireN2x), "%s %dx Wire", mat->displayName, n2);
    snprintf(buf, sizeof(buf), "2 %s -> 1 %s", wireNx, wireN2x);
    recipe(buf);
  }

  for (size_t w = 0; w < sizeof(wireBundleCounts) / sizeof(wireBundleCounts[0]);
       w++) {
    int n = wireBundleCounts[w];
    int half = n / 2;
    char wireNx[192], wireHalf[192];
    snprintf(wireNx, sizeof(wireNx), "%s %dx Wire", mat->displayName, n);
    if (half == 1)
      snprintf(wireHalf, sizeof(wireHalf), "%s", wire1x);
    else
      snprintf(wireHalf, sizeof(wireHalf), "%s %dx Wire", mat->displayName,
               half);
    snprintf(buf, sizeof(buf), "1 %s -> 2 %s", wireNx, wireHalf);
    recipe(buf);
  }
}

RECIPE_MODULE(ComponentCraftingRecipes, "crafting_table", VOLT_ULV) {
  MaterialData_ForEachMaterial(ComponentCraftMaterial);
  shaped("1 O Ring", "RR.", ".T.", "...", "R=Rubber", "T=~1 tool:hammer");
  shaped("1 Coal Dust", "O..", ".T.", "...", "O=Raw Coal Ore",
         "T=~1 tool:hammer");
  shaped("1 Iron Dust", "O..", ".T.", "...", "O=Raw Iron Ore",
         "T=~1 tool:hammer");
  shaped("1 Lead Dust", "O..", ".T.", "...", "O=Raw Lead Ore",
         "T=~1 tool:hammer");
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
