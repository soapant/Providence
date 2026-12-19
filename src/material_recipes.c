#include "recipes.h"
#include "material_data.h"
#include <stdio.h>
#include <string.h>

static bool MaterialMatchesFilter(const MaterialData *mat, uint32_t filter) {
  if (filter == MAT_FILTER_ALL)
    return true;
  if ((filter & MAT_FILTER_VOLTAGE) && Material_VoltageTierIndex(mat) >= 0)
    return true;
  if ((filter & MAT_FILTER_ORE) && mat->hasOre)
    return true;
  if ((filter & MAT_FILTER_CRYSTAL) && mat->hasCrystal)
    return true;
  return false;
}

static void MaterialExpandTemplate(const MaterialData *mat, const char *tmpl,
                                   char *out, size_t cap) {
  size_t o = 0;
  for (const char *p = tmpl; *p != '\0' && o + 1 < cap;) {
    if (p[0] == '%' && p[1] == '{') {
      const char *close = strchr(p + 2, '}');
      if (close != NULL) {
        char form[MATERIAL_NAME_MAX];
        size_t flen = (size_t)(close - (p + 2));
        if (flen >= sizeof(form))
          flen = sizeof(form) - 1;
        memcpy(form, p + 2, flen);
        form[flen] = '\0';
        const char *expanded = NULL;
        if (strcmp(form, "@material") == 0)
          expanded = mat->name;
        if (expanded == NULL)
          expanded = Material_FormName(form, mat->name);
        int n = snprintf(out + o, cap - o, "%s", expanded);
        if (n > 0)
          o += (size_t)n;
        p = close + 1;
        continue;
      }
    }
    out[o++] = *p++;
  }
  out[o] = '\0';
}

void Recipes_ForEachMaterialAt(const char *file, int line, uint32_t filter,
                               VoltageTier tier, const char *tmpl) {
  if (tmpl == NULL)
    return;
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL || !MaterialMatchesFilter(mat, filter))
      continue;
    char expanded[1024];
    MaterialExpandTemplate(mat, tmpl, expanded, sizeof(expanded));
    Recipe_AddTieredImpl(file, line, (int)tier, "%s", expanded);
  }
}

void Recipes_ForEachVoltageAt(const char *file, int line, const char *tmpl) {
  if (tmpl == NULL)
    return;
  for (VoltageTier t = VOLT_ULV; t <= VOLT_MAX; t++)
    Recipe_AddTieredImpl(file, line, (int)t, "%s", tmpl);
}

void Recipes_ForEachMaterialDo(uint32_t filter, RecipeMaterialFn fn,
                               void *user) {
  if (fn == NULL)
    return;
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL || !MaterialMatchesFilter(mat, filter))
      continue;
    fn(mat, user);
  }
}
