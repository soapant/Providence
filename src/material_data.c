#include "material_data.h"
#include "energy_tier.h"
#include "json.h"
#include "module_init.h"
#include "deps/stb_ds.h"
#include <ctype.h>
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

static const struct {
  const char *form;
  const char *fmt;
} formNames[] = {
    {"concentrated", "Concentrated {c}"},
    {"crushed", "Crushed {c}"},
    {"crushed_purified", "Purified Crushed {c}"},
    {"crushed_refined", "Refined Crushed {c}"},
    {"crystal", "{c} Crystal"},
    {"dust", "{c} Dust"},
    {"dust_impure", "Impure {c} Dust"},
    {"dust_pure", "Pure {c} Dust"},
    {"powder", "{c} Powder"},
    {"raw_ore", "Raw {c} Ore"},
    {"shard", "{c} Shard"},
    {"sludge", "{c} Sludge"},
    {"gear", "{c} Gear"},
    {"plate", "{c} Plate"},
    {"plate_double", "Double {c} Plate"},
    {"plate_dense", "Dense {c} Plate"},
    {"rod", "{c} Rod"},
    {"rod_long", "Long {c} Rod"},
    {"bolt", "{c} Bolt"},
    {"screw", "{c} Screw"},
    {"ring", "{c} Ring"},
    {"round", "{c} Round"},
    {"spring", "{c} Spring"},
    {"spring_small", "Small {c} Spring"},
    {"foil", "{c} Foil"},
    {"ingot", "{c} Ingot"},
    {"ingot_double", "Double {c} Ingot"},
    {"ingot_hot", "Hot {c} Ingot"},
    {"rotor", "{c} Rotor"},
    {"turbine_blade", "{c} Turbine Blade"},
    {"wire_fine", "{c} Fine Wire"},
    {"wire_1x", "{c} 1x Wire"},
    {"coil", "{c} Coil"},
    {"lens", "{c} Lens"},
    {"dust_small", "Small {c} Dust"},
    {"dust_tiny", "Tiny {c} Dust"},
};

void Material_ColorDisplay(const char *name, char *out, size_t cap) {
  if (out == NULL || cap == 0)
    return;
  out[0] = '\0';
  if (name == NULL)
    return;
  if (strcmp(name, "nbti") == 0) {
    snprintf(out, cap, "NbTi");
    return;
  }
  size_t pos = 0;
  for (const char *p = name; *p != '\0' && pos + 1 < cap;) {
    if (*p == '_') {
      p++;
      if (pos > 0 && pos + 1 < cap)
        out[pos++] = ' ';
      continue;
    }
    out[pos++] = (char)toupper((unsigned char)*p++);
    while (*p != '\0' && *p != '_' && pos + 1 < cap)
      out[pos++] = (char)tolower((unsigned char)*p++);
  }
  out[pos] = '\0';
}

#define FORM_NAME_RING 16
#define FORM_NAME_CAP 192

static unsigned FormNameHash(const char *s) {
  unsigned h = 5381u;
  while (*s != '\0')
    h = h * 33u + (unsigned char)*s++;
  return h;
}

#define FORM_CACHE_SIZE 16

typedef struct {
  char form[32];
  int index;
} FormCacheEntry;

static _Thread_local FormCacheEntry formCache[FORM_CACHE_SIZE];

static int FormFind(const char *form) {
  FormCacheEntry *ce = &formCache[FormNameHash(form) % FORM_CACHE_SIZE];
  if (ce->index > 0 && strcmp(ce->form, form) == 0)
    return ce->index - 1;
  for (size_t i = 0; i < sizeof(formNames) / sizeof(formNames[0]); i++) {
    if (strcmp(formNames[i].form, form) != 0)
      continue;
    snprintf(ce->form, sizeof(ce->form), "%s", form);
    ce->index = (int)i + 1;
    return (int)i;
  }
  return -1;
}

typedef struct {
  char *key;
  char *value;
} DisplayCacheEntry;

static _Thread_local DisplayCacheEntry *displayCache;

static char *DisplayCached(const char *color) {
  DisplayCacheEntry *e = shgetp_null(displayCache, color);
  if (e != NULL)
    return e->value;
  char display[MATERIAL_NAME_MAX];
  Material_ColorDisplay(color, display, sizeof(display));
  char *key = strdup(color);
  char *value = strdup(display);
  if (key == NULL || value == NULL) {
    free(key);
    free(value);
    return NULL;
  }
  shput(displayCache, key, value);
  return value;
}

char *Material_FormName(const char *form, const char *color) {
  static _Thread_local char ring[FORM_NAME_RING][FORM_NAME_CAP];
  static _Thread_local int ringNext;
  char *out = ring[ringNext];
  ringNext = (ringNext + 1) % FORM_NAME_RING;
  const size_t cap = FORM_NAME_CAP;
  out[0] = '\0';
  if (form == NULL || color == NULL)
    return out;
  char displayBuf[MATERIAL_NAME_MAX];
  char *display = DisplayCached(color);
  if (display == NULL) {
    Material_ColorDisplay(color, displayBuf, sizeof(displayBuf));
    display = displayBuf;
  }
  int fi = FormFind(form);
  if (fi >= 0) {
    size_t pos = 0;
    for (const char *p = formNames[fi].fmt; *p != '\0' && pos + 1 < cap;) {
      if (p[0] == '{' && p[1] == 'c' && p[2] == '}') {
        for (const char *c = display; *c != '\0' && pos + 1 < cap; c++)
          out[pos++] = *c;
        p += 3;
      } else {
        out[pos++] = *p++;
      }
    }
    out[pos] = '\0';
    return out;
  }
  char words[128];
  size_t pos = 0;
  bool upper = true;
  for (const char *p = form; *p != '\0' && pos + 1 < sizeof(words); p++) {
    if (*p == '_') {
      words[pos++] = ' ';
      upper = true;
    } else {
      words[pos++] = upper ? (char)toupper((unsigned char)*p) : *p;
      upper = false;
    }
  }
  words[pos] = '\0';
  snprintf(out, cap, "%s %s", display, words);
  return out;
}

static uint32_t MaterialNum(const Json *j, uint32_t def) {
  if (j != NULL && Json_Type(j) == JSON_NUM)
    return (uint32_t)Json_Num(j, 0);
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
  const Json *rows = Json_RootArray(root, "materials");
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
    m->fuelValue = (uint32_t)MaterialNum(Json_Get(el, "fuelValue"), 0);
    m->timeValue = Json_Num(Json_Get(el, "timeValue"), 0);
    m->hasOre = MaterialFlagTruthy(Json_Str(Json_Get(el, "hasOre")));
    m->hasCrystal = MaterialFlagTruthy(Json_Str(Json_Get(el, "hasCrystal")));
    m->veinWeight = (int)MaterialNum(Json_Get(el, "veinWeight"), 0);
    MaterialCopyField(m->companions, sizeof(m->companions),
                      Json_Str(Json_Get(el, "companions")));
    MaterialCopyField(m->crushChancedOutputs, sizeof(m->crushChancedOutputs),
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
    MaterialCopyField(m->tooltip, sizeof(m->tooltip),
                      Json_Str(Json_Get(el, "tooltip")));
    m->hasPLS = MaterialFlagTruthy(Json_Str(Json_Get(el, "hasPLS")));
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

const MaterialData *MaterialData_First(void) {
  return materialCount > 0 ? &materials[0] : NULL;
}

const MaterialData *MaterialData_Next(const MaterialData *mat) {
  if (mat == NULL)
    return NULL;
  const MaterialData *next = mat + 1;
  return next < materials + materialCount ? next : NULL;
}

int Material_VoltageTierIndex(const MaterialData *mat) {
  if (mat == NULL || mat->name[0] == '\0')
    return -1;
  VoltageTier_LoadData("core/voltage_data.json");
  for (int t = 0; t < VOLT_COUNT; t++) {
    const VoltageTierDef *td = VoltageTier_Get((VoltageTier)t);
    if (td != NULL && td->ingotMaterial != NULL &&
        strcmp(td->ingotMaterial, mat->name) == 0)
      return t;
  }
  return -1;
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

static void MaterialDataModule(void) {
  MaterialData_Load("core/material_data.json");
}

REGISTER_MODULE(MODULE_PRIO_MATERIAL_DATA, MaterialDataModule);
