#include "cable.h"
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

bool Cable_Register(CableDef def) {
  if (def.name == NULL || def.endTex == NULL || def.sideTex == NULL)
    return false;
  if (Cable_Find(def.name) != NULL)
    return true;
  if (cableCount >= MAX_CABLES)
    return false;
  cables[cableCount++] = def;

  BlockDef _b = {0};
  _b.name = def.name;
  _b.tex[0] = def.endTex;
  _b.tex[1] = def.endTex;
  _b.tex[2] = def.sideTex;
  _b.tex[3] = def.sideTex;
  _b.tex[4] = def.sideTex;
  _b.tex[5] = def.sideTex;
  _b.solid = true;
  _b.transparent = true;
  _b.shape = BLOCK_SHAPE_CABLE;
  _b.hardness = def.hardness > 0.0f ? def.hardness : 0.5f;
  _b.drop = def.drop != NULL ? def.drop : def.name;
  _b.slotTex = def.slotTex != NULL ? def.slotTex : def.sideTex;
  Block_Register(_b);
  return true;
}

int Cable_Count(void) { return cableCount; }

const CableDef *Cable_Get(int index) {
  if (index < 0 || index >= cableCount)
    return NULL;
  return &cables[index];
}

REGISTER_CABLE(cable, (.name = "Cable",
                       .endTex = "assets/item/cables/cable_end_base.png",
                       .sideTex = "assets/item/cables/cable_side_base.png",
                       .hardness = 0.5f));
