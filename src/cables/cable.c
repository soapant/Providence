#include "cable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

static CableDef cables[MAX_CABLES];
static int cableCount;

static const CableRating ratings[] = {
    {1, 2.0f / 16.0f},  {2, 4.0f / 16.0f},  {4, 6.0f / 16.0f},
    {8, 8.0f / 16.0f},  {16, 10.0f / 16.0f}, {32, 12.0f / 16.0f},
    {64, 14.0f / 16.0f},
};

int Cable_RatingCount(void) {
  return (int)(sizeof(ratings) / sizeof(ratings[0]));
}

const CableRating *Cable_GetRating(int index) {
  if (index < 0 || index >= Cable_RatingCount())
    return NULL;
  return &ratings[index];
}

float Cable_ThicknessForAmps(uint16_t amps) {
  for (int i = 0; i < Cable_RatingCount(); i++)
    if (ratings[i].amps == amps)
      return ratings[i].thickness;
  return 0.0f;
}

const CableDef *Cable_Find(const char *name) {
  if (name == NULL)
    return NULL;
  for (int i = 0; i < cableCount; i++)
    if (strcasecmp(cables[i].name, name) == 0)
      return &cables[i];
  return NULL;
}

static const char *CableDup(const char *s) { return s ? strdup(s) : NULL; }

static void CableFormatNumber(uint64_t value, char *out, size_t outSize) {
  char tmp[32];
  snprintf(tmp, sizeof(tmp), "%llu", (unsigned long long)value);
  size_t len = strlen(tmp);
  size_t oi = 0;
  for (size_t i = 0; i < len && oi + 1 < outSize; i++) {
    if (i > 0 && (len - i) % 3 == 0 && oi + 1 < outSize)
      out[oi++] = ',';
    out[oi++] = tmp[i];
  }
  out[oi] = '\0';
}

bool Cable_Register(CableDef def) {
  if (def.name == NULL || def.endTex == NULL || def.sideTex == NULL)
    return false;
  if (Cable_Find(def.name) != NULL)
    return true;
  if (cableCount >= MAX_CABLES)
    return false;

  CableDef stored = def;
  stored.name = CableDup(def.name);
  stored.endTex = CableDup(def.endTex);
  stored.sideTex = CableDup(def.sideTex);
  stored.drop = CableDup(def.drop);
  stored.slotTex = CableDup(def.slotTex);
  cables[cableCount++] = stored;

  BlockDef _b = {0};
  _b.name = stored.name;
  _b.tex[0] = stored.endTex;
  _b.tex[1] = stored.endTex;
  _b.tex[2] = stored.sideTex;
  _b.tex[3] = stored.sideTex;
  _b.tex[4] = stored.sideTex;
  _b.tex[5] = stored.sideTex;
  _b.solid = true;
  _b.transparent = true;
  _b.shape = BLOCK_SHAPE_CABLE;
  _b.hardness = stored.hardness > 0.0f ? stored.hardness : 0.5f;
  _b.drop = stored.drop != NULL ? stored.drop : stored.name;
  _b.slotTex = stored.slotTex != NULL ? stored.slotTex : stored.sideTex;
  _b.cableAmps = stored.amps;
  _b.cableMaxTier = (uint8_t)stored.maxTier;
  _b.cableThickness = stored.amps > 0 ? Cable_ThicknessForAmps(stored.amps) : 0.0f;
  _b.energyPortCount = 1;
  _b.energyPorts[0].storage = 0;
  _b.energyPorts[0].capacity = (uint64_t)stored.amps * (uint64_t)VoltageTier_EuPerTick(stored.maxTier) / 2;
  BlockId bid = Block_Register(_b);

  if (bid != BLOCK_AIR) {
    char tags[32];
    snprintf(tags, sizeof(tags), "cable_%u", stored.amps);
    char euText[32];
    uint64_t maxEu = VoltageTier_EuPerTick(stored.maxTier);
    CableFormatNumber(maxEu, euText, sizeof(euText));
    const char *tierName = VoltageTier_Name(stored.maxTier);
    char tooltip[96];
    snprintf(tooltip, sizeof(tooltip), "%s EU/t (%s)",euText, tierName != NULL ? tierName : "?");
    ItemDef idef = {0};
    idef.name = stored.name;
    idef.displayName = stored.name;
    idef.icon = stored.sideTex;
    idef.maxStack = 64;
    idef.type = ITEM_TYPE_BLOCK;
    idef.blockId = bid;
    idef.tags = tags;
    idef.tooltip = tooltip;
    Item_Register(idef);
  }
  return true;
}

int Cable_Count(void) { return cableCount; }

const CableDef *Cable_Get(int index) {
  if (index < 0 || index >= cableCount)
    return NULL;
  return &cables[index];
}

static bool Cable_RegisterVariant(const char *material,
                                  const char *displayName, VoltageTier maxTier,
                                  const CableRating *rating) {
  char name[64];
  char endTex[128];
  char sideTex[128];
  snprintf(name, sizeof(name), "%s Cable %uA", displayName, rating->amps);
  snprintf(endTex, sizeof(endTex), "assets/item/cables/%s_cable_end.png",
           material);
  snprintf(sideTex, sizeof(sideTex), "assets/item/cables/%s_cable_side_%u.png",
           material, rating->amps);
  CableDef def = {0};
  def.name = name;
  def.endTex = endTex;
  def.sideTex = sideTex;
  def.hardness = 0.5f;
  def.amps = rating->amps;
  def.maxTier = maxTier;
  return Cable_Register(def);
}

static int CableSplitCsv(char *line, char **fields, int maxFields) {
  int n = 0;
  char *p = line;
  while (n < maxFields) {
    fields[n++] = p;
    char *comma = strchr(p, ',');
    if (!comma)
      break;
    *comma = '\0';
    p = comma + 1;
  }
  return n;
}

bool Cable_RegisterMaterials(const char *csvPath) {
  if (csvPath == NULL)
    return false;
  FILE *f = fopen(csvPath, "r");
  if (f == NULL) {
    fprintf(stderr, "WARN: could not load cable materials: %s\n", csvPath);
    return false;
  }
  char line[512];
  bool any = false;
  bool header = true;
  while (fgets(line, sizeof(line), f) != NULL) {
    if (header) {
      header = false;
      continue;
    }
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
      line[--len] = '\0';
    if (len == 0)
      continue;
    char *fields[7];
    if (CableSplitCsv(line, fields, 7) < 7)
      continue;
    const char *tierName = fields[6];
    while (*tierName == ' ' || *tierName == '\t')
      tierName++;
    if (*tierName == '\0')
      continue;
    const VoltageTierDef *tier = VoltageTier_Find(tierName);
    if (tier == NULL) {
      fprintf(stderr, "WARN: cable material '%s' unknown tier '%s'\n",
              fields[0], tierName);
      continue;
    }
    const char *displayName = fields[5][0] != '\0' ? fields[5] : fields[0];
    for (int i = 0; i < Cable_RatingCount(); i++)
      if (Cable_RegisterVariant(fields[0], displayName, tier->tier,
                                Cable_GetRating(i)))
        any = true;
  }
  fclose(f);
  return any;
}
