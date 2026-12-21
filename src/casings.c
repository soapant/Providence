#include "block.h"
#include "energy_tier.h"
#include "json.h"
#include "module_init.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define CASING_DATA_PATH "core/casing_data.json"

static void CasingTextureName(const char *name, char *out, size_t cap) {
  size_t n = 0;
  for (const char *p = name; *p != '\0' && n + 1 < cap; p++) {
    unsigned char ch = (unsigned char)*p;
    if (isalnum(ch))
      out[n++] = (char)tolower(ch);
    else if (n > 0 && out[n - 1] != '_')
      out[n++] = '_';
  }
  while (n > 0 && out[n - 1] == '_')
    n--;
  out[n] = '\0';
}

static void CasingsInit(void) {
  Json *root = Json_ParseFile(CASING_DATA_PATH);
  if (root == NULL)
    return;
  const Json *rows = Json_RootArray(root, "casings");
  int count = Json_Len(rows);
  for (int i = 0; i < count; i++) {
    const Json *j = Json_At(rows, i);
    if (j == NULL || Json_Type(j) != JSON_OBJECT)
      continue;
    const char *name = Json_Str(Json_Get(j, "name"));
    if (name == NULL || name[0] == '\0')
      continue;
    char texName[128];
    CasingTextureName(name, texName, sizeof(texName));
    if (texName[0] == '\0')
      continue;
    char tex[160];
    snprintf(tex, sizeof(tex), "assets/block/casings/%s.png", texName);
    if (!FileExists(tex)) {
      TraceLog(LOG_WARNING, "[casings] missing texture %s for '%s'", tex, name);
      continue;
    }
    const VoltageTierDef *td = NULL;
    const char *tierName = Json_Str(Json_Get(j, "voltageTier"));
    if (tierName != NULL)
      td = VoltageTier_Find(tierName);
    BlockDef def = {0};
    def.name = name;
    for (int f = 0; f < 6; f++)
      def.tex[f] = tex;
    def.solid = true;
    def.hardness = 3.0f;
    if (td != NULL)
      def.minTier = (uint8_t)td->tier;
    Block_Register(def);
  }
  Json_Free(root);
}

REGISTER_MODULE(MODULE_PRIO_CASING_CONTENT, CasingsInit);
