#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "strbuf.h"
#include <stdio.h>

typedef struct {
  int inCount;
  int outWire;
  int outCount;
  int mode;
} WireRelation;

static const WireRelation wireRelations[] = {
    {1, 1, 2, 1}, {1, 2, 1, 2},   {1, 0, 8, 3},    {2, 4, 1, 4},
    {4, 8, 1, 8}, {8, 16, 1, 16}, {16, 32, 1, 32}, {32, 64, 1, 64},
};

static void RelationWiremillMaterial(const MaterialData *mat) {
  char inName[192];
  Material_FormName(inName, sizeof(inName), "ingot", mat->name);
  for (size_t r = 0; r < sizeof(wireRelations) / sizeof(wireRelations[0]);
       r++) {
    const WireRelation *rel = &wireRelations[r];
    char outName[192];
    if (rel->outWire > 0)
      snprintf(outName, sizeof(outName), "%s %dx Wire", mat->displayName,
               rel->outWire);
    else
      Material_FormName(outName, sizeof(outName), "wire_fine", mat->name);
    StrBuf buf;
    SB_Init(&buf);
    SB_Printf(&buf, "%d %s -> %d %s | mode:%d", rel->inCount, inName,
              rel->outCount, outName, rel->mode);
    recipe(buf.data);
    SB_Free(&buf);
  }
}

RECIPE_MODULE(WiremillRelationRecipes, "wiremill", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationWiremillMaterial);
}
