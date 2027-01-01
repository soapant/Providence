#include "ore_gen.h"
#include "block.h"
#include "energy_tier.h"
#include "json.h"
#include "material_data.h"
#include "module_init.h"
#include "platform.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ORE_MAX_ENTRIES 512
#define ORE_MIN_Y (-32)
#define ORE_MAX_Y 2
#define DEPOSIT_MAX 160
#define DEPOSIT_MISS_WEIGHT 8000

typedef struct {
  char name[64];
  BlockId oreBlock;
} OreEntry;

typedef struct {
  BlockId block;
  BlockId host;
  int weight;
  int radiusMin, radiusMax;
  int yMin, yMax;
  int depth;
  bool patch;
  bool surfaceHost;
  bool infinite;
  bool hasTier;
  uint8_t tier;
  uint64_t key;
} DepositEntry;

static DepositEntry deposits[DEPOSIT_MAX];
static int depositCount = 0;
static int depositTotalWeight = 0;

static OreEntry oreEntries[ORE_MAX_ENTRIES];
static int oreEntryCount = 0;
static BlockId oreStoneId = BLOCK_AIR;
static bool oreLoaded = false;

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

static uint64_t OreStringHash(const char *s) {
  uint64_t h = 1469598103934665603ULL;
  if (s == NULL)
    return h;
  while (*s != '\0') {
    h ^= (unsigned char)*s++;
    h *= 1099511628211ULL;
  }
  return h;
}

static uint64_t DepositStableKey(const DepositEntry *e) {
  BlockType *bt = Block_GetType(e->block);
  BlockType *ht = Block_GetType(e->host);
  char buf[256];
  snprintf(buf, sizeof(buf), "%s|%s|%d",
           bt != NULL && bt->name != NULL ? bt->name : "?",
           ht != NULL && ht->name != NULL ? ht->name : "?", e->patch ? 1 : 0);
  return OreMix(OreStringHash(buf));
}

static bool DepositHasBlock(BlockId block) {
  for (int i = 0; i < depositCount; i++) {
    if (deposits[i].block == block)
      return true;
  }
  return false;
}

static void DepositLoadData(const char *path);

void OreGen_LoadData(void) {
  if (oreLoaded)
    return;
  OreGen_LoadDataFrom("core/worldgen.json");
}

void OreGen_LoadDataFrom(const char *path) {

  oreEntryCount = 0;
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
    oreEntryCount++;
  }

  oreStoneId = Block_FromName("Stone");
  DepositLoadData(path);
  oreLoaded = true;
}

static void DepositLoadData(const char *path) {
  depositCount = 0;
  depositTotalWeight = 0;

  Json *root = Json_ParseFile(
      path != NULL && path[0] != '\0' ? path : "core/worldgen.json");
  if (root != NULL) {
    const Json *arr = Json_Get(root, "deposits");
    int n = Json_Len(arr);
    for (int i = 0; i < n && depositCount < DEPOSIT_MAX; i++) {
      const Json *j = Json_At(arr, i);
      const char *blockName = Json_Str(Json_Get(j, "block"));
      const char *hostName = Json_Str(Json_Get(j, "host"));
      BlockId block = blockName != NULL ? Block_FromName(blockName) : BLOCK_AIR;
      BlockId host = hostName != NULL ? Block_FromName(hostName) : BLOCK_AIR;
      if (block == BLOCK_AIR || host == BLOCK_AIR) {

        fprintf(stderr, "WARN: worldgen deposit block/host not found: %s/%s\n",
                blockName != NULL ? blockName : "?",
                hostName != NULL ? hostName : "?");
        continue;
      }
      int weight = (int)Json_Num(Json_Get(j, "weight"), 0);
      if (weight <= 0) {
        fprintf(stderr, "WARN: worldgen deposit weight <= 0, skipping %s\n",
                blockName != NULL ? blockName : "?");
        continue;
      }
      DepositEntry *e = &deposits[depositCount];
      memset(e, 0, sizeof(*e));
      e->block = block;
      e->host = host;
      e->weight = weight;
      e->radiusMin = (int)Json_Num(Json_Get(j, "radiusMin"), 1);
      e->radiusMax = (int)Json_Num(Json_Get(j, "radiusMax"), e->radiusMin);
      if (e->radiusMax < e->radiusMin)
        e->radiusMax = e->radiusMin;
      e->yMin = (int)Json_Num(Json_Get(j, "yMin"), ORE_MIN_Y);
      e->yMax = (int)Json_Num(Json_Get(j, "yMax"), ORE_MAX_Y);
      if (e->yMax < e->yMin)
        e->yMax = e->yMin;
      e->depth = (int)Json_Num(Json_Get(j, "depth"), 1);
      if (e->depth < 1)
        e->depth = 1;
      const char *shape = Json_Str(Json_Get(j, "shape"));
      e->patch = shape != NULL && strcmp(shape, "patch") == 0;
      const Json *surf = Json_Get(j, "surfaceHost");
      e->surfaceHost = surf != NULL ? Json_Bool(surf, false) : e->patch;
      const Json *inf = Json_Get(j, "infinite");
      e->infinite = inf != NULL ? Json_Bool(inf, false) : false;
      const char *tierName = Json_Str(Json_Get(j, "tier"));
      if (tierName != NULL && tierName[0] != '\0') {
        const VoltageTierDef *td = VoltageTier_Find(tierName);
        if (td != NULL) {
          e->hasTier = true;
          e->tier = (uint8_t)td->tier;
          BlockType *bt = Block_GetType(e->block);
          if (bt != NULL && e->tier > bt->minTier)
            bt->minTier = e->tier;
        } else {
          fprintf(stderr, "WARN: unknown worldgen deposit tier '%s' for %s\n",
                  tierName, blockName != NULL ? blockName : "?");
        }
      }
      e->key = DepositStableKey(e);
      depositTotalWeight += e->weight;
      depositCount++;
    }
    Json_Free(root);
  }

  for (int i = 0; i < oreEntryCount && depositCount < DEPOSIT_MAX; i++) {
    if (DepositHasBlock(oreEntries[i].oreBlock))
      continue;
    const MaterialData *mat = MaterialData_Find(oreEntries[i].name);
    if (mat == NULL)
      continue;
    const VoltageTierDef *td = VoltageTier_Find(mat->maxTier);
    int tierIdx = td != NULL ? (int)td->tier : 0;
    int w = 3200 >> (tierIdx + 3);
    if (w > 400)
      w = 400;
    if (w < 8)
      w = 8;
    if (oreStoneId == BLOCK_AIR)
      continue;
    DepositEntry *e = &deposits[depositCount];
    memset(e, 0, sizeof(*e));
    e->block = oreEntries[i].oreBlock;
    e->host = oreStoneId;
    e->weight = w;
    e->radiusMin = 2;
    e->radiusMax = 4;
    e->depth = 2;
    e->patch = true;
    e->surfaceHost = true;
    e->infinite = true;
    e->key = DepositStableKey(e);
    depositTotalWeight += e->weight;
    depositCount++;
  }
}

static bool DepositRollChunk(uint64_t seed, int chunkX, int chunkZ,
                             const DepositEntry **out, int *cx, int *cz,
                             int *cy, int *radius) {
  if (depositCount == 0)
    return false;
  uint64_t rng = OreMix(OreSetSeed(seed, chunkX, chunkZ) ^ 0xDE90511ULL);
  uint32_t roll =
      OreRandBelow(&rng, (uint32_t)(depositTotalWeight + DEPOSIT_MISS_WEIGHT));
  const DepositEntry *picked = NULL;
  for (int i = 0; i < depositCount; i++) {
    if (roll < (uint32_t)deposits[i].weight) {
      picked = &deposits[i];
      break;
    }
    roll -= (uint32_t)deposits[i].weight;
  }
  if (picked == NULL)
    return false;
  *out = picked;
  *cx = chunkX * CHUNK_SIZE + (int)OreRandBelow(&rng, CHUNK_SIZE);
  *cz = chunkZ * CHUNK_SIZE + (int)OreRandBelow(&rng, CHUNK_SIZE);
  int yRange = picked->yMax - picked->yMin + 1;
  *cy = picked->yMin +
        (yRange > 0 ? (int)OreRandBelow(&rng, (uint32_t)yRange) : 0);
  int rRange = picked->radiusMax - picked->radiusMin + 1;
  *radius = picked->radiusMin +
            (rRange > 0 ? (int)OreRandBelow(&rng, (uint32_t)rRange) : 0);
  return true;
}

static bool DepositRollChunkStable(World *world, int chunkX, int chunkZ,
                                   const DepositEntry **out, int *cx, int *cz,
                                   int *cy, int *radius) {
  if (world == NULL || depositCount == 0)
    return false;
  uint32_t scale = world->depositScale;
  if (scale == 0)
    scale = OreGen_DefaultDepositScale();
  uint64_t base = OreSetSeed(world->seed, chunkX, chunkZ);
  const DepositEntry *best = NULL;
  uint64_t bestScore = UINT64_MAX;
  uint64_t bestHash = 0;
  for (int i = 0; i < depositCount; i++) {
    const DepositEntry *e = &deposits[i];
    if (e->weight <= 0)
      continue;
    uint64_t h = OreMix(base ^ e->key);
    uint32_t roll = (uint32_t)(h % scale);
    if (roll >= (uint32_t)e->weight)
      continue;
    uint64_t score = ((uint64_t)roll << 32) / (uint32_t)e->weight;
    if (score < bestScore) {
      bestScore = score;
      best = e;
      bestHash = h;
    }
  }
  if (best == NULL)
    return false;
  *out = best;
  uint64_t hx = OreMix(bestHash ^ 0x243F6A8885A308D3ULL);
  uint64_t hz = OreMix(bestHash ^ 0x13198A2E03707344ULL);
  uint64_t hy = OreMix(bestHash ^ 0xA4093822299F31D0ULL);
  uint64_t hr = OreMix(bestHash ^ 0x082EFA98EC4E6C89ULL);
  *cx = chunkX * CHUNK_SIZE + (int)(hx % CHUNK_SIZE);
  *cz = chunkZ * CHUNK_SIZE + (int)(hz % CHUNK_SIZE);
  int yRange = best->yMax - best->yMin + 1;
  *cy = best->yMin + (yRange > 0 ? (int)(hy % (uint32_t)yRange) : 0);
  int rRange = best->radiusMax - best->radiusMin + 1;
  *radius = best->radiusMin + (rRange > 0 ? (int)(hr % (uint32_t)rRange) : 0);
  return true;
}

static void DepositPlacePatch(Chunk *chunk, const DepositEntry *e, int cx,
                              int cz, int radius) {
  int planeLy = WORLD_FLAT_Y - WORLD_HEIGHT_BASE;
  if (planeLy < 0 || planeLy >= WORLD_HEIGHT)
    return;
  for (int lx = 0; lx < CHUNK_SIZE; lx++) {
    for (int lz = 0; lz < CHUNK_SIZE; lz++) {
      int gx = chunk->chunkX * CHUNK_SIZE + lx;
      int gz = chunk->chunkZ * CHUNK_SIZE + lz;
      int dx = gx - cx, dz = gz - cz;
      if (dx * dx + dz * dz > radius * radius)
        continue;
      if (chunk->blocks[lx][planeLy][lz] != e->host)
        continue;
      for (int k = 0; k < e->depth; k++) {
        int wy = WORLD_FLAT_Y + k;
        int ly = wy - WORLD_HEIGHT_BASE;
        if (ly < 0 || ly >= WORLD_HEIGHT)
          break;
        chunk->blocks[lx][ly][lz] = e->block;
      }
    }
  }
}

static void DepositPlaceBlob(Chunk *chunk, const DepositEntry *e, int cx,
                             int cy, int cz, int radius) {
  (void)cy;
  int planeLy = WORLD_FLAT_Y - WORLD_HEIGHT_BASE;
  if (planeLy < 0 || planeLy >= WORLD_HEIGHT)
    return;
  for (int ox = -radius; ox <= radius; ox++) {
    for (int oz = -radius; oz <= radius; oz++) {
      int horizontal2 = radius * radius - ox * ox - oz * oz;
      if (horizontal2 < 0)
        continue;
      int height = 0;
      while ((height + 1) * (height + 1) <= horizontal2)
        height++;
      int wx = cx + ox, wz = cz + oz;
      int lx = wx - chunk->chunkX * CHUNK_SIZE;
      int lz = wz - chunk->chunkZ * CHUNK_SIZE;
      if (lx < 0 || lx >= CHUNK_SIZE || lz < 0 || lz >= CHUNK_SIZE)
        continue;
      if (chunk->blocks[lx][planeLy][lz] != e->host)
        continue;
      for (int d = 0; d <= height; d++) {
        int wy = WORLD_FLAT_Y + d;
        int ly = wy - WORLD_HEIGHT_BASE;
        if (ly < 0 || ly >= WORLD_HEIGHT)
          break;
        chunk->blocks[lx][ly][lz] = e->block;
      }
    }
  }
}

static void DepositPlaceInChunk(World *world, Chunk *chunk) {
  if (depositCount == 0 || chunk == NULL)
    return;
  uint64_t seed = world != NULL ? world->seed : 0;
  for (int dsx = -1; dsx <= 1; dsx++) {
    for (int dsz = -1; dsz <= 1; dsz++) {
      const DepositEntry *e = NULL;
      int cx = 0, cz = 0, cy = 0, radius = 0;
      bool rolled =
          world->worldgenVersion != 0
              ? DepositRollChunkStable(world, chunk->chunkX + dsx,
                                       chunk->chunkZ + dsz, &e, &cx, &cz, &cy,
                                       &radius)
              : DepositRollChunk(seed, chunk->chunkX + dsx, chunk->chunkZ + dsz,
                                 &e, &cx, &cz, &cy, &radius);
      if (!rolled)
        continue;
      if (e->patch)
        DepositPlacePatch(chunk, e, cx, cz, radius);
      else
        DepositPlaceBlob(chunk, e, cx, cy, cz, radius);
    }
  }
}

uint32_t OreGen_DefaultDepositScale(void) {
  uint64_t total = (uint64_t)depositTotalWeight + DEPOSIT_MISS_WEIGHT;
  if (total == 0 || total > UINT32_MAX)
    total = UINT32_MAX;
  return (uint32_t)total;
}

int OreGen_DepositCount(void) {
  if (!oreLoaded)
    OreGen_LoadData();
  return depositCount;
}

BlockId OreGen_DepositBlock(int index) {
  if (!oreLoaded)
    OreGen_LoadData();
  if (index < 0 || index >= depositCount)
    return BLOCK_AIR;
  return deposits[index].block;
}

void OreGen_PlaceInChunk(World *world, Chunk *chunk) {
  if (!oreLoaded || chunk == NULL)
    return;
  DepositPlaceInChunk(world, chunk);
}

bool OreGen_FindDepositForBlock(BlockId block, OreGenDepositInfo *out) {
  if (block == BLOCK_AIR || out == NULL)
    return false;
  if (!oreLoaded)
    OreGen_LoadData();
  for (int i = 0; i < depositCount; i++) {
    if (deposits[i].block == block) {
      BlockType *ht = Block_GetType(deposits[i].host);
      out->block = deposits[i].block;
      out->host = deposits[i].host;
      out->hostName = (ht != NULL && ht->name != NULL) ? ht->name : "";
      out->weight = deposits[i].weight;
      out->totalWeight = depositTotalWeight;
      out->infinite = deposits[i].infinite;
      out->hasTier = deposits[i].hasTier;
      out->tier = deposits[i].tier;
      return true;
    }
  }
  return false;
}

static void OreGenModule(void) { OreGen_LoadData(); }

REGISTER_MODULE(MODULE_PRIO_ORE_GEN, OreGenModule);
