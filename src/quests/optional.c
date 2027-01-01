#include "quests.h"
#include "recipes.h"
#include "module_init.h"
#include "material_data.h"
#include "energy_tier.h"
#include "block.h"
#include "ore_gen.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define RING_CELL_ASPECT 1.0
#define RING_MIN_RADIUS 1.0
#define RING_SPACING 3.0

typedef struct {
  int count;
  double rx, ry;
  double cx, cy;
} OreRing;

static void titleCase(const char *src, char *dst, size_t cap) {
  size_t j = 0;
  int newWord = 1;
  for (size_t i = 0; src[i] && j + 1 < cap; i++) {
    char c = src[i];
    if (c == '_') {
      dst[j++] = ' ';
      newWord = 1;
    } else {
      dst[j++] = newWord ? (char)toupper((unsigned char)c) : c;
      newWord = 0;
    }
  }
  dst[j] = '\0';
}

static bool nameSeen(const char names[][64], int count, const char *name) {
  for (int i = 0; i < count; i++)
    if (strcmp(names[i], name) == 0)
      return true;
  return false;
}

static void sanitizeId(const char *src, char *dst, size_t cap) {
  size_t j = 0;
  for (size_t i = 0; src[i] && j + 1 < cap; i++) {
    unsigned char c = (unsigned char)src[i];
    if (isalnum(c))
      dst[j++] = (char)tolower(c);
    else if (c == ' ' || c == '_' || c == '-') {
      if (j > 0 && dst[j - 1] != '_')
        dst[j++] = '_';
    }
  }
  while (j > 0 && dst[j - 1] == '_')
    j--;
  dst[j] = '\0';
}

static OreRing oreRingLayout(void) {
  OreRing r = {0};
  char seen[256][64];
  int seenCount = 0;
  for (int i = 0; i < MaterialData_Count(); i++) {
    const MaterialData *m = MaterialData_Get(i);
    if (!m->hasOre)
      continue;
    char display[64];
    titleCase(m->name, display, sizeof display);
    char blockName[64];
    snprintf(blockName, sizeof blockName, "%s Ore", display);
    if (seenCount < 256 && !nameSeen(seen, seenCount, blockName)) {
      snprintf(seen[seenCount++], 64, "%s", blockName);
    }
  }
  for (int i = 0; i < OreGen_DepositCount(); i++) {
    BlockId b = OreGen_DepositBlock(i);
    BlockType *t = Block_GetType(b);
    const char *name = (t && t->name) ? t->name : NULL;
    if (!name || name[0] == '\0')
      continue;
    if (seenCount < 256 && !nameSeen(seen, seenCount, name)) {
      snprintf(seen[seenCount++], 64, "%s", name);
    }
  }
  r.count = seenCount;

  r.ry = fmax(RING_MIN_RADIUS, r.count * RING_SPACING / (4.0 * M_PI));
  r.rx = r.ry / RING_CELL_ASPECT;

  r.cx = r.rx + 1.0;
  r.cy = r.ry + 1.0;
  return r;
}

void QuestRegOres(void) {
  OreRing ring = oreRingLayout();
  char buf[512];

  snprintf(buf, sizeof buf,
           "opt_main | Optional | icon:Iron Ore | pos:%.3f,%.3f | scale:6 |"
           " tasks: check | rewards: 1 ULV Mystery Box |"
           " desc: Optional quests for skipping the tedious parts of the game,"
           " like exploring for ores. Check them off to get starter ores and"
           " other useful supplies so you can focus on building and automating."
           " None of these are required.",
           ring.cx, ring.cy);
  quest(buf);

  if (ring.count == 0)
    return;

  char seen[256][64];
  int seenCount = 0;
  int k = 0;

  for (int pass = 0; pass < 2; pass++) {
    if (pass == 0) {
      for (int i = 0; i < MaterialData_Count(); i++) {
        const MaterialData *m = MaterialData_Get(i);
        if (!m->hasOre)
          continue;
        char display[64];
        titleCase(m->name, display, sizeof display);
        char blockName[64];
        snprintf(blockName, sizeof blockName, "%s Ore", display);
        if (nameSeen(seen, seenCount, blockName))
          continue;
        if (seenCount < 256)
          snprintf(seen[seenCount++], 64, "%s", blockName);

        double angle = -M_PI / 2.0 + 2.0 * M_PI * k / ring.count;
        double x = ring.cx + ring.rx * cos(angle);
        double y = ring.cy + ring.ry * sin(angle);
        k++;

        const char *tier = (m->maxTier[0] != '\0') ? m->maxTier : "ULV";
        OreGenDepositInfo dep = {0};
        BlockId bid = Block_FromName(blockName);
        if (bid != BLOCK_AIR && OreGen_FindDepositForBlock(bid, &dep) &&
            dep.hasTier) {
          const char *dt = VoltageTier_Name((VoltageTier)dep.tier);
          if (dt)
            tier = dt;
        }
        snprintf(buf, sizeof buf,
                 "opt_ore_%s | %s | icon:%s | pos:%.3f,%.3f | scale:1.5 | "
                 "repeatable:600s | sci:%s |"
                 " dep:opt_main | tasks: check | rewards: 64 %s",
                 m->name, blockName, blockName, x, y, tier, blockName);
        quest(buf);
      }
    } else {
      for (int i = 0; i < OreGen_DepositCount(); i++) {
        BlockId b = OreGen_DepositBlock(i);
        BlockType *t = Block_GetType(b);
        const char *name = (t && t->name) ? t->name : NULL;
        if (!name || name[0] == '\0')
          continue;
        if (nameSeen(seen, seenCount, name))
          continue;
        if (seenCount < 256)
          snprintf(seen[seenCount++], 64, "%s", name);

        double angle = -M_PI / 2.0 + 2.0 * M_PI * k / ring.count;
        double x = ring.cx + ring.rx * cos(angle);
        double y = ring.cy + ring.ry * sin(angle);
        k++;

        char id[64];
        sanitizeId(name, id, sizeof id);
        OreGenDepositInfo dep = {0};
        const char *tier = "ULV";
        if (OreGen_FindDepositForBlock(b, &dep) && dep.hasTier)
          tier = VoltageTier_Name((VoltageTier)dep.tier);
        snprintf(buf, sizeof buf,
                 "opt_ore_%s | %s | icon:%s | pos:%.3f,%.3f | scale:1.5 | "
                 "repeatable:600s | sci:%s |"
                 " dep:opt_main | tasks: check | rewards: 64 %s",
                 id, name, name, x, y, tier ? tier : "ULV", name);
        quest(buf);
      }
    }
  }
}

QUEST_CHAPTER(OptionalQuests, "optional", "Optional QOL", "Iron Ore",
              VOLT_ULV) {
  QuestRegOres();
}
