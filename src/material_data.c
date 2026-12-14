#include "material_data.h"
#include "json.h"
#include "module_init.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define MATERIAL_MAX 4096

static MaterialData materials[MATERIAL_MAX];
static int materialCount;
static bool materialLoaded;

static void MaterialCopyField(char *dst, size_t cap, const char *src) {
  if (src == NULL) {
    dst[0] = '\0';
    return;
  }
  snprintf(dst, cap, "%s", src);
}

static bool MaterialFlagTruthy(const char *v) {
  if (v == NULL)
    return false;
  return strcasecmp(v, "yes") == 0 || strcasecmp(v, "true") == 0 ||
         strcmp(v, "1") == 0;
}

static uint32_t MaterialNum(const Json *j, uint32_t def) {
  const char *s = Json_Str(j);
  if (s == NULL || s[0] == '\0')
    return def;
  return (uint32_t)strtoul(s, NULL, 10);
}

bool MaterialData_Load(const char *jsonPath) {
  if (materialLoaded)
    return true;
  if (jsonPath == NULL)
    return false;
  Json *root = Json_ParseFile(jsonPath);
  if (root == NULL) {
    fprintf(stderr, "WARN: could not load material data: %s\n", jsonPath);
    return false;
  }
  const Json *rows =
      Json_Type(root) == JSON_ARRAY ? root : Json_Get(root, "materials");
  int count = Json_Len(rows);
  for (int i = 0; i < count && materialCount < MATERIAL_MAX; i++) {
    const Json *el = Json_At(rows, i);
    if (Json_Type(el) != JSON_OBJECT)
      continue;
    const char *name = Json_Str(Json_Get(el, "name"));
    if (name == NULL || name[0] == '\0')
      continue;
    MaterialData *m = &materials[materialCount];
    memset(m, 0, sizeof(*m));
    MaterialCopyField(m->name, sizeof(m->name), name);
    MaterialCopyField(m->hex, sizeof(m->hex), Json_Str(Json_Get(el, "hex")));
    MaterialCopyField(m->displayName, sizeof(m->displayName),
                      Json_Str(Json_Get(el, "displayName")));
    MaterialCopyField(m->maxTier, sizeof(m->maxTier),
                      Json_Str(Json_Get(el, "maxTier")));
    m->euLossPerBlock = MaterialNum(Json_Get(el, "euLossPerBlock"), 0);
    m->timeValue = Json_Num(Json_Get(el, "timeValue"), 0);
    m->hasOre = MaterialFlagTruthy(Json_Str(Json_Get(el, "hasOre")));
    m->hasCrystal = MaterialFlagTruthy(Json_Str(Json_Get(el, "hasCrystal")));
    m->veinWeight = (int)MaterialNum(Json_Get(el, "veinWeight"), 0);
    MaterialCopyField(m->companions, sizeof(m->companions),
                      Json_Str(Json_Get(el, "companions")));
    MaterialCopyField(m->crushChancedOutputs,
                      sizeof(m->crushChancedOutputs),
                      Json_Str(Json_Get(el, "crush_chanced_outputs")));
    MaterialCopyField(m->crushFluid, sizeof(m->crushFluid),
                      Json_Str(Json_Get(el, "crush_fluid")));
    MaterialCopyField(m->crushOutputFluid, sizeof(m->crushOutputFluid),
                      Json_Str(Json_Get(el, "crush_output_fluid")));
    MaterialCopyField(m->concentration, sizeof(m->concentration),
                      Json_Str(Json_Get(el, "concentration")));
    MaterialCopyField(m->washFluid, sizeof(m->washFluid),
                      Json_Str(Json_Get(el, "wash_fluid")));
    MaterialCopyField(m->washOutputFluid, sizeof(m->washOutputFluid),
                      Json_Str(Json_Get(el, "wash_output_fluid")));
    MaterialCopyField(m->process, sizeof(m->process),
                      Json_Str(Json_Get(el, "process")));
    MaterialCopyField(m->routeExtra, sizeof(m->routeExtra),
                      Json_Str(Json_Get(el, "routeExtra")));
    MaterialCopyField(m->smeltRoute, sizeof(m->smeltRoute),
                      Json_Str(Json_Get(el, "smeltRoute")));
    MaterialCopyField(m->precipitant, sizeof(m->precipitant),
                      Json_Str(Json_Get(el, "precipitant")));
    MaterialCopyField(m->purifyFluid, sizeof(m->purifyFluid),
                      Json_Str(Json_Get(el, "purify_fluid")));
    materialCount++;
  }
  Json_Free(root);
  materialLoaded = true;
  return true;
}

int MaterialData_Count(void) { return materialCount; }

const MaterialData *MaterialData_Get(int index) {
  if (index < 0 || index >= materialCount)
    return NULL;
  return &materials[index];
}

const MaterialData *MaterialData_Find(const char *name) {
  if (name == NULL)
    return NULL;
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < materialCount; i++) {
    if (strcasecmp(materials[i].name, name) == 0)
      return &materials[i];
  }
  return NULL;
}

void MaterialData_ForEachMaterial(void (*fn)(const MaterialData *mat)) {
  if (fn == NULL)
    return;
  MaterialData_Load("core/material_data.json");
  for (int i = 0; i < materialCount; i++)
    fn(&materials[i]);
}

static void MaterialDataModule(void) {
  MaterialData_Load("core/material_data.json");
}

REGISTER_MODULE(MODULE_PRIO_MATERIAL_DATA, MaterialDataModule);
