#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "strbuf.h"
#include <math.h>

typedef struct {
  const char *outForm;
  int outCount;
  int mode;
  double timeMult;
} BenderRelation;

static const BenderRelation benderRelations[] = {
    {"plate", 1, 1, 1.0},
    {"foil", 8, 10, 0.5},
};

static long RelationTicks(double timeMult, const MaterialData *mat) {
  double tv = mat != NULL && mat->timeValue > 0 ? mat->timeValue : 1.0;
  long t = (long)llrint(20.0 * timeMult * tv);
  return t < 1 ? 1 : t;
}

static void RelationBenderMaterial(const MaterialData *mat) {
  char inName[192];
  Material_FormName(inName, sizeof(inName), "ingot", mat->name);
  for (size_t r = 0; r < sizeof(benderRelations) / sizeof(benderRelations[0]);
       r++) {
    const BenderRelation *rel = &benderRelations[r];
    char outName[192];
    Material_FormName(outName, sizeof(outName), rel->outForm, mat->name);
    StrBuf buf;
    SB_Init(&buf);
    SB_Printf(&buf, "%d %s -> %d %s | %ldt | mode:%d", 1, inName, rel->outCount,
              outName, RelationTicks(rel->timeMult, mat), rel->mode);
    recipe(buf.data);
    SB_Free(&buf);
  }
}

RECIPE_MODULE(BenderRelationRecipes, "bender", VOLT_ULV) {
  MaterialData_ForEachMaterial(RelationBenderMaterial);
}
