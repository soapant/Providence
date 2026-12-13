#include "ore_gen.h"
#include "block.h"
#include "material_data.h"
#include "module_init.h"
#include "platform.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ORE_MAX_ENTRIES 512
#define ORE_MAX_COMPANIONS 8
#define ORE_SET_SIZE 64
#define ORE_PRIMARY_CHANCE 100u
#define ORE_SECONDARY_CHANCE 50u
#define ORE_SCATTER_CHANCE 50u
#define ORE_MIN_Y (-32)
#define ORE_MAX_Y 2
#define ORE_GANGUE_PCT 25

typedef struct {
  char name[64];
  BlockId oreBlock;
  int veinWeight;

  int companionIdx[ORE_MAX_COMPANIONS];
  int companionWeight[ORE_MAX_COMPANIONS];
  int companionCount;
} OreEntry;

typedef struct {
  int entryIdx;
  int originX, originY, originZ;
  int radius;
  uint64_t veinSalt;
} OreVein;

static OreEntry oreEntries[ORE_MAX_ENTRIES];
static int oreEntryCount = 0;
static int orePrimaryPool[ORE_MAX_ENTRIES];
static int orePrimaryCount = 0;
static int orePrimaryTotalWeight = 0;
static BlockId oreStoneId = BLOCK_AIR;
static bool oreLoaded = false;

#define ORE_VEIN_CACHE_MAX 1024
static OreVein oreVeinCache[ORE_VEIN_CACHE_MAX];
static int oreVeinCacheCount = 0;
static uint64_t oreVeinCacheSeed = 0;
static int oreVeinCacheSetX = 0;
static int oreVeinCacheSetZ = 0;
static uint64_t oreVeinCacheRngEnd = 0;
static bool oreVeinCacheValid = false;
static PlatformMutex oreVeinCacheMutex;

static uint64_t OreMix(uint64_t x) {
  x ^= x >> 30;
  x *= 0xBF58476D1CE4E5B9ULL;
  x ^= x >> 27;
  x *= 0x94D049BB133111EBULL;
  x ^= x >> 31;
  return x;
}

static uint32_t OreRandBelow(uint64_t *state, uint32_t n) {
  if (n == 0)
    return 0;
  *state += 0x9E3779B97F4A7C15ULL;
  return (uint32_t)((OreMix(*state) >> 32) % n);
}

static uint64_t OreSetSeed(uint64_t worldSeed, int setX, int setZ) {
  uint64_t h = 0x51AB3F9E3779B97FULL ^ worldSeed * 0xC2B2AE3D27D4EB4FULL ^
               (uint64_t)(uint32_t)setX * 0xC2B2AE3D27D4EB4FULL ^
               (uint64_t)(uint32_t)setZ * 0x165667B19E3779F9ULL;
  return OreMix(h);
}

static int OreFindEntry(const char *name, int len) {
  for (int i = 0; i < oreEntryCount; i++) {
    if ((int)strlen(oreEntries[i].name) == len &&
        strncmp(oreEntries[i].name, name, (size_t)len) == 0)
      return i;
  }
  return -1;
}


void OreGen_LoadData(void) {
  if (oreLoaded)
    return;

  char(*companionStrs)[MATERIAL_COMPANIONS_MAX] =
      calloc(ORE_MAX_ENTRIES, MATERIAL_COMPANIONS_MAX);
  if (companionStrs == NULL)
    return;

  for (int i = 0; i < MaterialData_Count() && oreEntryCount < ORE_MAX_ENTRIES;
       i++) {
    const MaterialData *mat = MaterialData_Get(i);
    if (mat == NULL || !mat->hasOre)
      continue;
    const char *disp =
        mat->displayName[0] != '\0' ? mat->displayName : mat->name;
    char blockName[128];
    snprintf(blockName, sizeof(blockName), "%s Ore", disp);
    BlockId oreBlock = Block_FromName(blockName);
    if (oreBlock == BLOCK_AIR) {
      fprintf(stderr, "WARN: ore block not found, skipping %s (%s)\n",
              mat->name, blockName);
      continue;
    }
    OreEntry *e = &oreEntries[oreEntryCount];
    memset(e, 0, sizeof(*e));
    snprintf(e->name, sizeof(e->name), "%s", mat->name);
    e->oreBlock = oreBlock;
    e->veinWeight = mat->veinWeight;
    snprintf(companionStrs[oreEntryCount], sizeof(companionStrs[oreEntryCount]),
             "%s", mat->companions);
    oreEntryCount++;
  }

  for (int i = 0; i < oreEntryCount; i++) {
    if (companionStrs[i][0] == '\0')
      continue;
    OreEntry *e = &oreEntries[i];
    char *p = companionStrs[i];
    while (*p != '\0' && e->companionCount < ORE_MAX_COMPANIONS) {
      char *semi = strchr(p, ';');
      char *colon = strchr(p, ':');
      if (colon == NULL || (semi != NULL && semi < colon))
        break;
      int clen = (int)(colon - p);
      int cidx = OreFindEntry(p, clen);
      int weight = atoi(colon + 1);
      if (cidx < 0) {
        char cname[64];
        int cn = clen < 63 ? clen : 63;
        memcpy(cname, p, (size_t)cn);
        cname[cn] = '\0';
        if (MaterialData_Find(cname) == NULL)
          fprintf(stderr, "WARN: unknown ore companion '%.*s' for %s\n", clen,
                  p, e->name);
      } else if (cidx == i) {
        fprintf(stderr, "WARN: ore %s lists itself as companion\n", e->name);
      } else if (weight > 0) {
        e->companionIdx[e->companionCount] = cidx;
        e->companionWeight[e->companionCount] = weight;
        e->companionCount++;
      }
      if (semi == NULL)
        break;
      p = semi + 1;
    }
  }

  orePrimaryCount = 0;
  orePrimaryTotalWeight = 0;
  for (int i = 0; i < oreEntryCount; i++) {
    if (oreEntries[i].veinWeight > 0) {
      orePrimaryPool[orePrimaryCount++] = i;
      orePrimaryTotalWeight += oreEntries[i].veinWeight;
    }
  }
  free(companionStrs);
  oreStoneId = Block_FromName("Stone");
  PlatformMutexInit(&oreVeinCacheMutex);
  oreLoaded = true;
}

static int OreFloorDiv64(int v) {
  return v >= 0 ? v / ORE_SET_SIZE : -((-v + ORE_SET_SIZE - 1) / ORE_SET_SIZE);
}

static int OrePickWeighted(uint64_t *rng, const int *pool, int poolCount,
                           int totalWeight) {
  if (poolCount <= 0 || totalWeight <= 0)
    return -1;
  uint32_t roll = OreRandBelow(rng, (uint32_t)totalWeight);
  for (int i = 0; i < poolCount; i++) {
    int w = oreEntries[pool[i]].veinWeight;
    if (roll < (uint32_t)w)
      return pool[i];
    roll -= (uint32_t)w;
  }
  return pool[poolCount - 1];
}

static bool OrePlaceBlock(Chunk *chunk, int wx, int wy, int wz, BlockId ore) {
  int lx = wx - chunk->chunkX * CHUNK_SIZE;
  int lz = wz - chunk->chunkZ * CHUNK_SIZE;
  if (lx < 0 || lx >= CHUNK_SIZE || lz < 0 || lz >= CHUNK_SIZE)
    return false;
  int ly = wy - WORLD_HEIGHT_BASE;
  if (ly < 0 || ly >= WORLD_HEIGHT)
    return false;
  if (chunk->blocks[lx][ly][lz] == oreStoneId) {
    chunk->blocks[lx][ly][lz] = ore;
    return true;
  }
  return false;
}

static void OrePlaceVein(Chunk *chunk, const OreVein *vein) {
  const OreEntry *e = &oreEntries[vein->entryIdx];
  int r = vein->radius;
  int placed = 0;
  for (int ox = -r; ox <= r; ox++)
    for (int oy = -r; oy <= r; oy++)
      for (int oz = -r; oz <= r; oz++) {
        if (ox * ox + oy * oy + oz * oz > r * r)
          continue;
        int wx = vein->originX + ox;
        int wy = vein->originY + oy;
        int wz = vein->originZ + oz;
        if (wy < ORE_MIN_Y || wy > ORE_MAX_Y)
          continue;
        uint64_t h = OreMix(vein->veinSalt ^
                            OreMix((uint64_t)(uint32_t)(wx * 73856093) ^
                                   (uint64_t)(uint32_t)(wy * 19349663) ^
                                   (uint64_t)(uint32_t)(wz * 83492791)));
        if ((int)(h % 100) < ORE_GANGUE_PCT)
          continue;
        if (OrePlaceBlock(chunk, wx, wy, wz, e->oreBlock) && ++placed >= 14)
          goto veinDone;
      }
  veinDone:;
}

static void OreRollVein(uint64_t *rng, int entryIdx, int setOriginX,
                        int setOriginZ, OreVein *out) {
  out->entryIdx = entryIdx;
  out->originX = setOriginX + (int)OreRandBelow(rng, ORE_SET_SIZE);
  out->originZ = setOriginZ + (int)OreRandBelow(rng, ORE_SET_SIZE);
  out->originY = ORE_MIN_Y +
                 (int)OreRandBelow(rng, (uint32_t)(ORE_MAX_Y - ORE_MIN_Y + 1));
  out->radius = 1 + (int)OreRandBelow(rng, 2);
  out->veinSalt = OreMix(*rng ^ 0x1111111111111111ULL);
}

static void OreRollSetVeins(uint64_t seed, int setX, int setZ, int setOriginX,
                            int setOriginZ) {
  uint64_t rng = OreSetSeed(seed, setX, setZ);
  oreVeinCacheCount = 0;
  int primaryIdx = -1;
  if (OreRandBelow(&rng, 100) < ORE_PRIMARY_CHANCE) {
    int picked = OrePickWeighted(&rng, orePrimaryPool, orePrimaryCount,
                                 orePrimaryTotalWeight);
    if (picked >= 0) {
      primaryIdx = picked;
      int nVeins = 640 + (int)OreRandBelow(&rng, 256);
      for (int i = 0; i < nVeins && oreVeinCacheCount < ORE_VEIN_CACHE_MAX;
           i++) {
        OreRollVein(&rng, picked, setOriginX, setOriginZ,
                    &oreVeinCache[oreVeinCacheCount++]);
      }
    }
  }
  if (primaryIdx >= 0 && OreRandBelow(&rng, 100) < ORE_SECONDARY_CHANCE) {
    const OreEntry *pe = &oreEntries[primaryIdx];
    if (pe->companionCount > 0) {
      int total = 0;
      for (int i = 0; i < pe->companionCount; i++)
        total += pe->companionWeight[i];
      if (total > 0) {
        uint32_t roll = OreRandBelow(&rng, (uint32_t)total);
        int cidx = -1;
        for (int i = 0; i < pe->companionCount; i++) {
          if (roll < (uint32_t)pe->companionWeight[i]) {
            cidx = pe->companionIdx[i];
            break;
          }
          roll -= (uint32_t)pe->companionWeight[i];
        }
        if (cidx >= 0 && cidx != primaryIdx) {
          int nVeins = 16 + (int)OreRandBelow(&rng, 17);
          for (int i = 0; i < nVeins && oreVeinCacheCount < ORE_VEIN_CACHE_MAX;
               i++) {
            OreRollVein(&rng, cidx, setOriginX, setOriginZ,
                        &oreVeinCache[oreVeinCacheCount++]);
          }
        }
      }
    }
  }
  oreVeinCacheRngEnd = rng;
  oreVeinCacheSeed = seed;
  oreVeinCacheSetX = setX;
  oreVeinCacheSetZ = setZ;
  oreVeinCacheValid = true;
}

void OreGen_PlaceInChunk(World *world, Chunk *chunk) {
  if (!oreLoaded || chunk == NULL || oreStoneId == BLOCK_AIR)
    return;
  int setX = OreFloorDiv64(chunk->chunkX * CHUNK_SIZE);
  int setZ = OreFloorDiv64(chunk->chunkZ * CHUNK_SIZE);
  int setOriginX = setX * ORE_SET_SIZE;
  int setOriginZ = setZ * ORE_SET_SIZE;
  uint64_t seed = world != NULL ? world->seed : 0;
  OreVein *veins = NULL;
  int veinCount = 0;
  uint64_t rng = 0;
  PlatformMutexLock(&oreVeinCacheMutex);
  if (!oreVeinCacheValid || oreVeinCacheSeed != seed ||
      oreVeinCacheSetX != setX || oreVeinCacheSetZ != setZ)
    OreRollSetVeins(seed, setX, setZ, setOriginX, setOriginZ);
  veinCount = oreVeinCacheCount;
  rng = oreVeinCacheRngEnd;
  if (veinCount > 0) {
    veins = malloc((size_t)veinCount * sizeof(OreVein));
    if (veins != NULL)
      memcpy(veins, oreVeinCache, (size_t)veinCount * sizeof(OreVein));
  }
  PlatformMutexUnlock(&oreVeinCacheMutex);
  if (veins != NULL) {
    for (int i = 0; i < veinCount; i++)
      OrePlaceVein(chunk, &veins[i]);
    free(veins);
  }

  int scatterIdx = -1;
  int scatterCount = 0;
  if (OreRandBelow(&rng, 100) < ORE_SCATTER_CHANCE) {
    scatterIdx = OrePickWeighted(&rng, orePrimaryPool, orePrimaryCount,
                                 orePrimaryTotalWeight);
    if (scatterIdx >= 0)
      scatterCount = 32 + (int)OreRandBelow(&rng, 33);
  }


  if (scatterIdx >= 0) {
    const OreEntry *e = &oreEntries[scatterIdx];
    uint64_t srng = OreMix(rng ^ 0x3333333333333333ULL);
    for (int k = 0; k < scatterCount; k++) {
      int wx = setOriginX + (int)OreRandBelow(&srng, ORE_SET_SIZE);
      int wz = setOriginZ + (int)OreRandBelow(&srng, ORE_SET_SIZE);
      int wy = ORE_MIN_Y +
               (int)OreRandBelow(&srng, (uint32_t)(ORE_MAX_Y - ORE_MIN_Y + 1));
      OrePlaceBlock(chunk, wx, wy, wz, e->oreBlock);
    }
  }

}

bool OreGen_NearestVein(uint64_t seed, int x, int z, int *outEntryIdx,
                        int *outOriginX, int *outOriginZ, int *outRadius,
                        int *outCount) {
  if (!oreLoaded)
    return false;
  int setX = OreFloorDiv64(x);
  int setZ = OreFloorDiv64(z);
  int setOriginX = setX * ORE_SET_SIZE;
  int setOriginZ = setZ * ORE_SET_SIZE;
  PlatformMutexLock(&oreVeinCacheMutex);
  if (!oreVeinCacheValid || oreVeinCacheSeed != seed ||
      oreVeinCacheSetX != setX || oreVeinCacheSetZ != setZ)
    OreRollSetVeins(seed, setX, setZ, setOriginX, setOriginZ);
  int bestIdx = -1;
  long bestDist = 0;
  int bestCount = 0;
  for (int i = 0; i < oreVeinCacheCount; i++) {
    const OreVein *v = &oreVeinCache[i];
    long dx = (long)v->originX - x;
    long dz = (long)v->originZ - z;
    long d = dx * dx + dz * dz;
    if (bestIdx < 0 || d < bestDist) {
      bestDist = d;
      bestIdx = v->entryIdx;
      if (outOriginX)
        *outOriginX = v->originX;
      if (outOriginZ)
        *outOriginZ = v->originZ;
      if (outRadius)
        *outRadius = v->radius;
      bestCount = 1;
    } else if (v->entryIdx == bestIdx && d <= bestDist + 256) {
      bestCount++;
    }
  }
  int count = oreVeinCacheCount;
  PlatformMutexUnlock(&oreVeinCacheMutex);
  if (bestIdx < 0 || count == 0)
    return false;
  if (outEntryIdx)
    *outEntryIdx = bestIdx;
  if (outCount)
    *outCount = bestCount;
  return true;
}

bool OreGen_VeinAt(uint64_t seed, int x, int y, int z, char *outName,
                   size_t nameCap, int *outOriginX, int *outOriginY,
                   int *outOriginZ, int *outRadius, int *outCount) {
  if (!oreLoaded)
    return false;
  int setX = OreFloorDiv64(x);
  int setZ = OreFloorDiv64(z);
  int setOriginX = setX * ORE_SET_SIZE;
  int setOriginZ = setZ * ORE_SET_SIZE;
  PlatformMutexLock(&oreVeinCacheMutex);
  if (!oreVeinCacheValid || oreVeinCacheSeed != seed ||
      oreVeinCacheSetX != setX || oreVeinCacheSetZ != setZ)
    OreRollSetVeins(seed, setX, setZ, setOriginX, setOriginZ);
  (void)y;
  int bestIdx = -1;
  int bestOx = 0, bestOy = 0, bestOz = 0, bestR = 0, bestCount = 0;
  long bestD = 0;
  for (int i = 0; i < oreVeinCacheCount; i++) {
    const OreVein *v = &oreVeinCache[i];
    long dx = (long)x - v->originX;
    long dz = (long)z - v->originZ;
    long d = dx * dx + dz * dz;
    long reach = (long)v->radius + 4;
    if (d > reach * reach)
      continue;
    if (bestIdx < 0 || d < bestD) {
      bestD = d;
      bestIdx = v->entryIdx;
      bestOx = v->originX;
      bestOy = v->originY;
      bestOz = v->originZ;
      bestR = v->radius;
      bestCount = 1;
    } else if (v->entryIdx == bestIdx) {
      bestCount++;
    }
  }
  PlatformMutexUnlock(&oreVeinCacheMutex);
  if (bestIdx < 0)
    return false;
  if (outName && nameCap > 0)
    snprintf(outName, nameCap, "%s", oreEntries[bestIdx].name);
  if (outOriginX)
    *outOriginX = bestOx;
  if (outOriginY)
    *outOriginY = bestOy;
  if (outOriginZ)
    *outOriginZ = bestOz;
  if (outRadius)
    *outRadius = bestR;
  if (outCount)
    *outCount = bestCount;
  return true;
}

static void OreGenModule(void) { OreGen_LoadData(); }
REGISTER_MODULE(MODULE_PRIO_ORE_GEN, OreGenModule);
