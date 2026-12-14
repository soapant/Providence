#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <math.h>
#include <stdio.h>

typedef struct {
  const char *outForm;
  int inCount;
  int outCount;
  int outWire;
  double timeMult;
  const char *mold;
} ExtruderRelation;

static const ExtruderRelation extruderRelations[] = {
    {"plate", 1, 1, 0, 1.0, "Extruder Mold Plate"},
    {"rod", 1, 2, 0, 0.5, "Extruder Mold Rod"},
    {"rod_long", 1, 1, 0, 1.0, "Extruder Mold Long Rod"},
    {"bolt", 1, 4, 0, 0.25, "Extruder Mold Bolt"},
    {"ring", 1, 4, 0, 0.5, "Extruder Mold Ring"},
    {"gear", 1, 1, 0, 2.0, "Extruder Mold Gear"},
    {"gear_small", 1, 2, 0, 1.0, "Extruder Mold Small Gear"},
    {"rotor", 1, 1, 0, 3.0, "Extruder Mold Rotor"},
    {"foil", 1, 4, 0, 0.25, "Extruder Mold Foil"},
    {"block", 9, 1, 0, 4.5, "Extruder Mold Block"},
    {NULL, 1, 2, 1, 0.5, "Extruder Mold Wire"},
};

static long RelationTicks(double timeMult, const MaterialData *mat) {
  double tv = mat != NULL && mat->timeValue > 0 ? mat->timeValue : 1.0;
  long t = (long)llrint(20.0 * timeMult * tv);
  return t < 1 ? 1 : t;
}

static void RelationExtruderMaterial(const MaterialData *mat) {
  char inName[192];
  Material_FormName(inName, sizeof(inName), "ingot", mat->name);
  for (size_t r = 0;
       r < sizeof(extruderRelations) / sizeof(extruderRelations[0]); r++) {
    const ExtruderRelation *rel = &extruderRelations[r];
    char outName[192];
    if (rel->outForm != NULL)
      Material_FormName(outName, sizeof(outName), rel->outForm, mat->name);
    else
      snprintf(outName, sizeof(outName), "%s %dx Wire", mat->displayName,
               rel->outWire);
    char buf[512];
    snprintf(buf, sizeof(buf), "%d %s + ~1 %s -> %d %s | %ldt",
             rel->inCount, inName, rel->mold, rel->outCount, outName,
             RelationTicks(rel->timeMult, mat));
    recipe(buf);
  }
  char plateName[192], pipeName[192];
  Material_FormName(plateName, sizeof(plateName), "plate", mat->name);
  Material_FormName(pipeName, sizeof(pipeName), "pipe", mat->name);
  char pipeBuf[512];
  snprintf(pipeBuf, sizeof(pipeBuf),
           "1 %s + ~1 Extruder Mold Normal Pipe -> "
           "1 %s",
           plateName, pipeName);
  recipe(pipeBuf);
}

RECIPE_MODULE(ExtruderRelationRecipes, "extruder", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationExtruderMaterial);
  recipe("3 Kaolin Dust + 1 Silica Dust -> 1 Unfired Ceramic Tube");
}
