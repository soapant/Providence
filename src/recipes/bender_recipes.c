#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include <math.h>
#include <stdio.h>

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

static void MaterialRecipes(const MaterialData *mat, void *user) {
  (void)user;
  char *inName = Material_FormName("ingot", mat->name);
  for (size_t r = 0; r < sizeof(benderRelations) / sizeof(benderRelations[0]);
       r++) {
    const BenderRelation *rel = &benderRelations[r];
    char *outName = Material_FormName(rel->outForm, mat->name);
    char buf[512];
    snprintf(buf, sizeof(buf), "%d %s -> %d %s | %ldt | mode:%d", 1, inName,
             rel->outCount, outName, RelationTicks(rel->timeMult, mat),
             rel->mode);
    recipe(buf);
  }
}

RECIPE_MODULE(BenderRelationRecipes, "bender", VOLT_ULV) {
  Recipes_ForEachMaterialDo(MAT_FILTER_ALL, MaterialRecipes, NULL);
}
