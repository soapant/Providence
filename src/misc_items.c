#include "block.h"
#include "deps/raylib.h"
#include "energy_tier.h"
#include "items.h"
#include "json.h"
#include "module_init.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define MISC_DATA_PATH "core/misc_data.json"

static void MiscTextureName(const char *name, char *out, size_t cap) {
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

static ItemType MiscItemType(const char *type) {
  if (type == NULL)
    return ITEM_TYPE_MATERIAL;
  if (strcmp(type, "tool") == 0)
    return ITEM_TYPE_TOOL;
  if (strcmp(type, "consumable") == 0)
    return ITEM_TYPE_CONSUMABLE;
  if (strcmp(type, "block") == 0)
    return ITEM_TYPE_BLOCK;
  return ITEM_TYPE_MATERIAL;
}

static BlockId MiscRegisterBlock(const Json *j, const char *name,
                                 const char *fallbackIcon) {
  const char *blockName = Json_Str(Json_Get(j, "block"));
  if (blockName == NULL || blockName[0] == '\0')
    blockName = name;

  BlockId existing = Block_FromName(blockName);
  if (existing != BLOCK_AIR)
    return existing;

  const char *tex = Json_Str(Json_Get(j, "texture"));
  if (tex == NULL || tex[0] == '\0')
    tex = fallbackIcon;

  BlockDef b = {0};
  b.name = blockName;
  b.tex[0] = tex;
  b.tex[1] = tex;
  b.tex[2] = tex;
  b.tex[3] = tex;
  b.tex[4] = tex;
  b.tex[5] = tex;
  b.hardness = (float)Json_Num(Json_Get(j, "hardness"), 3.0);
  b.solid = true;
  const char *drop = Json_Str(Json_Get(j, "drop"));
  const char *dropItem = Json_Str(Json_Get(j, "dropItem"));
  int dropChance = (int)Json_Num(Json_Get(j, "dropChance"), 0);
  if (drop != NULL && drop[0] != '\0')
    b.drop = drop;
  if (dropItem != NULL && dropItem[0] != '\0')
    b.dropItem = dropItem;
  if (dropChance > 0)
    b.dropChance = (uint8_t)dropChance;

  BlockId bid = Block_Register(b);
  if (bid == BLOCK_AIR) {
    TraceLog(LOG_WARNING, "[misc] failed to register block '%s'", blockName);
    return BLOCK_AIR;
  }
  return bid;
}

static void MiscItemsInit(void) {
  Json *root = Json_ParseFile(MISC_DATA_PATH);
  if (root == NULL)
    return;
  const Json *rows = Json_RootArray(root, "items");
  int count = Json_Len(rows);
  for (int i = 0; i < count; i++) {
    const Json *j = Json_At(rows, i);
    if (j == NULL || Json_Type(j) != JSON_OBJECT)
      continue;
    const char *name = Json_Str(Json_Get(j, "name"));
    if (name == NULL || name[0] == '\0')
      continue;
    char texName[128];
    MiscTextureName(name, texName, sizeof(texName));
    if (texName[0] == '\0')
      continue;
    char icon[192];
    snprintf(icon, sizeof(icon), "assets/item/tinted/%s.png", texName);
    if (!FileExists(icon)) {
      TraceLog(LOG_WARNING, "[misc] missing texture %s for '%s'", icon, name);
      continue;
    }

    ItemDef def = {0};
    def.name = name;
    const char *display = Json_Str(Json_Get(j, "displayName"));
    def.displayName = display != NULL ? display : name;
    def.icon = icon;
    def.maxStack = (uint32_t)Json_Num(Json_Get(j, "maxStack"), 64);
    def.type = MiscItemType(Json_Str(Json_Get(j, "type")));

    if (def.type == ITEM_TYPE_BLOCK) {
      BlockId bid = MiscRegisterBlock(j, name, icon);
      if (bid != BLOCK_AIR)
        def.blockId = (uint16_t)bid;
    }

    def.tags = Json_Str(Json_Get(j, "tags"));
    def.tooltip = Json_Str(Json_Get(j, "tooltip"));
    const char *tier = Json_Str(Json_Get(j, "tier"));
    if (tier != NULL) {
      const VoltageTierDef *td = VoltageTier_Find(tier);
      if (td != NULL)
        def.scienceTier = (uint8_t)td->tier;
    }
    Item_Register(def);
  }
  Json_Free(root);
}

REGISTER_MODULE(MODULE_PRIO_MACHINE_CONTENT, MiscItemsInit);
