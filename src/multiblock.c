#include "multiblock.h"
#include "machines.h"
#include "providence.h"
#include <limits.h>
#include "world_internal.h"

static uint64_t MultiblockPatternContentHash(const Multiblock *pattern,
                                             int *outRadius);

static bool MultiblockChunkLoaded(struct World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return true;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = c != NULL && c->state != CHUNK_QUEUED;
  WORLD_UNLOCK(world);
  return ok;
}

bool Multiblock_FromLayers(const char *const *layers, int layerCount,
                           int layerRows, const MbLegendEntry *legend,
                           int legendCount, Multiblock *out) {
  if (layers == NULL || layerCount <= 0 || layerRows <= 0 || legend == NULL ||
      legendCount <= 0 || out == NULL)
    return false;
  int width = (int)strlen(layers[0]);
  if (width <= 0)
    return false;
  char controllerCh = '\0';
  int controllerLegends = 0;
  for (int i = 0; i < legendCount; i++) {
    if (!legend[i].controller)
      continue;
    controllerLegends++;
    controllerCh = legend[i].ch;
  }
  if (controllerLegends != 1) {
    TraceLog(LOG_ERROR, "[multiblock] legend needs exactly one controller");
    return false;
  }
  int controllerLayer = -1;
  int controllerRow = -1;
  int controllerCol = -1;
  int count = 0;
  for (int li = 0; li < layerCount; li++) {
    for (int ri = 0; ri < layerRows; ri++) {
      const char *row = layers[li * layerRows + ri];
      if (row == NULL || (int)strlen(row) != width) {
        TraceLog(LOG_ERROR, "[multiblock] layer %d row %d has wrong width", li,
                 ri);
        return false;
      }
      for (int ci = 0; ci < width; ci++) {
        char ch = row[ci];
        if (ch == ' ')
          continue;
        const MbLegendEntry *entry = NULL;
        for (int k = 0; k < legendCount; k++)
          if (legend[k].ch == ch) {
            entry = &legend[k];
            break;
          }
        if (entry == NULL) {
          TraceLog(LOG_ERROR, "[multiblock] unknown layer char '%c'", ch);
          return false;
        }
        if (ch == controllerCh) {
          if (controllerLayer >= 0) {
            TraceLog(LOG_ERROR, "[multiblock] controller appears twice");
            return false;
          }
          controllerLayer = li;
          controllerRow = ri;
          controllerCol = ci;
        }
        count++;
      }
    }
  }
  if (controllerLayer < 0) {
    TraceLog(LOG_ERROR, "[multiblock] controller missing from layers");
    return false;
  }
  MultiblockCell *cells = malloc(sizeof(MultiblockCell) * (size_t)count);
  if (cells == NULL)
    return false;
  char **legendNames = calloc((size_t)legendCount, sizeof(char *));
  if (legendNames == NULL) {
    free(cells);
    return false;
  }
  for (int i = 0; i < legendCount; i++) {
    if (legend[i].name == NULL)
      continue;
    legendNames[i] = strdup(legend[i].name);
    if (legendNames[i] == NULL) {
      for (int k = 0; k < i; k++)
        free(legendNames[k]);
      free(legendNames);
      free(cells);
      return false;
    }
  }
  int n = 0;
  for (int li = 0; li < layerCount; li++) {
    for (int ri = 0; ri < layerRows; ri++) {
      const char *row = layers[li * layerRows + ri];
      for (int ci = 0; ci < width; ci++) {
        char ch = row[ci];
        if (ch == ' ')
          continue;
        const MbLegendEntry *entry = NULL;
        int entryIndex = -1;
        for (int k = 0; k < legendCount; k++)
          if (legend[k].ch == ch) {
            entry = &legend[k];
            entryIndex = k;
            break;
          }
        if (entry == NULL)
          continue;
        MultiblockCell cell = {0};
        cell.dx = ci - controllerCol;
        cell.dy = li - controllerLayer;
        cell.dz = ri - controllerRow;
        cell.optional = entry->optional;
        cell.busKind = entry->busKind;
        if (entry->busKind != BUS_NONE) {
          cell.id = BLOCK_AIR;
        } else if (entry->anyOf != NULL && entry->anyOfCount > 0) {
          cell.id = BLOCK_AIR;
          cell.anyOf = entry->anyOf;
          cell.anyOfCount = entry->anyOfCount;
        } else if (entry->anyBlock) {
          cell.id = MB_ANY_BLOCK;
        } else if (entry->name != NULL) {
          cell.id = BLOCK_AIR;
          cell.name = legendNames[entryIndex];
        } else {
          cell.id = entry->id;
        }
        cells[n++] = cell;
      }
    }
  }
  out->cells = cells;
  out->cellCount = n;
  free(legendNames);
  (void)MultiblockPatternContentHash(out, NULL);
  return true;
}

static int mbRotations[24][3][3];
static bool mbRotationsReady = false;

static void MultiblockInitRotations(void) {
  if (mbRotationsReady)
    return;
  int n = 0;
  for (int a = 0; a < 3; a++)
    for (int b = 0; b < 3; b++)
      for (int c = 0; c < 3; c++) {
        if (a == b || b == c || a == c)
          continue;
        int perm[3] = {a, b, c};
        int inv = 0;
        for (int i = 0; i < 3; i++)
          for (int j = i + 1; j < 3; j++)
            if (perm[i] > perm[j])
              inv++;
        int parity = (inv % 2) ? -1 : 1;
        for (int s0 = -1; s0 <= 1; s0 += 2)
          for (int s1 = -1; s1 <= 1; s1 += 2)
            for (int s2 = -1; s2 <= 1; s2 += 2) {
              int signs[3] = {s0, s1, s2};
              if (parity * s0 * s1 * s2 != 1)
                continue;
              for (int r = 0; r < 3; r++)
                for (int col = 0; col < 3; col++)
                  mbRotations[n][r][col] = 0;
              for (int r = 0; r < 3; r++)
                mbRotations[n][r][perm[r]] = signs[r];
              n++;
            }
      }
  mbRotationsReady = true;
}

void Multiblock_CellPos(struct World *world, int x, int y, int z,
                        const Multiblock *pattern, const MultiblockCell *cell,
                        int facingOverride, int rotOverride, int *outX,
                        int *outY, int *outZ) {
  int dx = cell->dx;
  int dy = cell->dy;
  int dz = cell->dz;
  if (pattern->anyOrientation) {
    MultiblockInitRotations();
    int r = (rotOverride >= 0 && rotOverride < 24) ? rotOverride : 0;
    int rx = mbRotations[r][0][0] * dx + mbRotations[r][0][1] * dy +
             mbRotations[r][0][2] * dz;
    int ry = mbRotations[r][1][0] * dx + mbRotations[r][1][1] * dy +
             mbRotations[r][1][2] * dz;
    int rz = mbRotations[r][2][0] * dx + mbRotations[r][2][1] * dy +
             mbRotations[r][2][2] * dz;
    dx = rx;
    dy = ry;
    dz = rz;
  } else if (!pattern->ignoreFacing) {
    int facing = facingOverride != INT32_MIN
                     ? facingOverride
                     : World_GetBlockFacing(world, x, y, z);
    BlockFacing f = (BlockFacing)BlockFacing_Normalize(facing);
    int bx, by, bz, cx, cy, cz;
    BlockDir_ToOffset(BlockDir_LocalToWorld(BLOCK_DIR_POS_X, f), &bx, &by, &bz);
    BlockDir_ToOffset(BlockDir_LocalToWorld(BLOCK_DIR_POS_Z, f), &cx, &cy, &cz);
    int rx = dx * bx + dz * cx;
    int rz = dx * bz + dz * cz;
    dx = rx;
    dz = rz;
  }
  *outX = x + dx;
  *outY = y + dy;
  *outZ = z + dz;
}

typedef struct {
  const char *name;
  BlockId id;
} MultiblockNameCacheEntry;

static MultiblockNameCacheEntry *multiblockNameCache;

static BlockId MultiblockResolveName(const char *name) {
  for (int i = 0; i < (int)arrlen(multiblockNameCache); i++) {
    if (multiblockNameCache[i].name == name)
      return multiblockNameCache[i].id;
  }
  BlockId id = Block_FromName(name);
  arrpush(multiblockNameCache, ((MultiblockNameCacheEntry){name, id}));
  return id;
}

static bool MultiblockCellMatchesExact(const MultiblockCell *cell,
                                       BlockId actual) {
  if (cell->anyOfCount > 0 && cell->anyOf != NULL) {
    for (int i = 0; i < cell->anyOfCount; i++) {
      if (cell->anyOf[i] == MB_ANY_BLOCK) {
        if (actual != BLOCK_AIR)
          return true;
      } else if (cell->anyOf[i] == actual) {
        return true;
      }
    }
    return false;
  }
  if (cell->busKind != BUS_NONE) {
    BlockType *bt = Block_GetType(actual);
    return bt != NULL && bt->busKind == cell->busKind;
  }
  if (cell->name != NULL) {
    BlockId resolvedId = MultiblockResolveName(cell->name);
    if (resolvedId == BLOCK_AIR)
      return false;
    return actual == resolvedId;
  }
  if (cell->id == MB_ANY_BLOCK)
    return actual != BLOCK_AIR;
  return actual == cell->id;
}

bool Multiblock_CellMatches(const MultiblockCell *cell, BlockId actual) {
  if (MultiblockCellMatchesExact(cell, actual))
    return true;
  if (cell->busKind != BUS_NONE)
    return false;
  BlockType *actualType = Block_GetType(actual);
  if (actualType == NULL || actualType->busKind == BUS_NONE)
    return false;
  if (cell->anyOfCount == 0 && cell->anyOf == NULL && cell->name == NULL &&
      cell->id == BLOCK_AIR)
    return false;
  return true;
}

static bool MultiblockCellLinkable(struct World *world, int x, int y, int z,
                                   const Multiblock *pattern,
                                   const MultiblockCell *cell,
                                   int facingOverride, int rotOverride,
                                   int *outX, int *outY, int *outZ) {
  int px, py, pz;
  Multiblock_CellPos(world, x, y, z, pattern, cell, facingOverride, rotOverride,
                     &px, &py, &pz);
  if (px == x && py == y && pz == z)
    return false;
  BlockId actual = (BlockId)World_GetBlock(world, px, py, pz);
  if (actual == BLOCK_AIR)
    return false;
  if (!Multiblock_CellMatches(cell, actual))
    return false;
  *outX = px;
  *outY = py;
  *outZ = pz;
  return true;
}

static void MultiblockUnlinkOwnEx(struct World *world, int x, int y, int z,
                                  const Multiblock *pattern,
                                  const Multiblock *exceptPattern,
                                  int exceptRot) {
  int storedFacing =
      World_BlockStateGetInt(world, x, y, z, BLOCK_MB_FACING_KEY, INT32_MIN);
  int storedRot = World_BlockStateGetInt(world, x, y, z, BLOCK_MB_ROT_KEY, -1);
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(world, x, y, z, pattern, cell, storedFacing, storedRot,
                       &px, &py, &pz);
    if (px == x && py == y && pz == z)
      continue;
    if (exceptPattern != NULL) {
      bool shared = false;
      for (int j = 0; j < exceptPattern->cellCount && !shared; j++) {
        int ex, ey, ez;
        Multiblock_CellPos(world, x, y, z, exceptPattern,
                           &exceptPattern->cells[j], INT32_MIN, exceptRot, &ex,
                           &ey, &ez);
        shared = ex == px && ey == py && ez == pz;
      }
      if (shared)
        continue;
    }
    int cx, cy, cz;
    if (World_GetBlockController(world, px, py, pz, &cx, &cy, &cz) && cx == x &&
        cy == y && cz == z)
      World_ClearBlockController(world, px, py, pz);
  }
}

static void MultiblockUnlinkOwn(struct World *world, int x, int y, int z,
                                const Multiblock *pattern) {
  MultiblockUnlinkOwnEx(world, x, y, z, pattern, NULL, -1);
}

static uint64_t MultiblockMix(uint64_t h, uint64_t v) {
  return h ^ (v + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2));
}

typedef struct {
  const Multiblock *pattern;
  const MultiblockCell *cells;
  int cellCount;
  uint64_t hash;
  int radius;
} MultiblockContentHashEntry;

static MultiblockContentHashEntry *mbContentHashes;
static int mbContentHashCount;
static int mbContentHashCap;

static uint64_t MultiblockPatternContentHash(const Multiblock *pattern,
                                             int *outRadius) {
  for (int i = 0; i < mbContentHashCount; i++) {
    MultiblockContentHashEntry *e = &mbContentHashes[i];
    if (e->pattern == pattern && e->cells == pattern->cells &&
        e->cellCount == pattern->cellCount) {
      if (outRadius != NULL)
        *outRadius = e->radius;
      return e->hash;
    }
  }
  uint64_t h = 0xB5297A4D9E3779B9ULL;
  int radius = 0;
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int ax = cell->dx < 0 ? -cell->dx : cell->dx;
    int ay = cell->dy < 0 ? -cell->dy : cell->dy;
    int az = cell->dz < 0 ? -cell->dz : cell->dz;
    int m = ax > ay ? ax : ay;
    if (az > m)
      m = az;
    if (m > radius)
      radius = m;
    uint64_t cellHash =
        (uint64_t)(uint32_t)(cell->dx * 73856093 ^ cell->dy * 19349663 ^
                             cell->dz * 83492791 ^ (int)cell->id ^
                             (int)cell->resolvedId ^
                             cell->anyOfCount * 2654435761u ^
                             cell->busKind * 40503u);
    if (cell->optional)
      cellHash ^= 0x9E3779B97F4A7C15ULL;
    h = MultiblockMix(h, cellHash);
  }
  if (mbContentHashCount >= mbContentHashCap) {
    int newCap = mbContentHashCap > 0 ? mbContentHashCap * 2 : 16;
    MultiblockContentHashEntry *grown = (MultiblockContentHashEntry *)realloc(
        mbContentHashes, (size_t)newCap * sizeof(MultiblockContentHashEntry));
    if (grown != NULL) {
      mbContentHashes = grown;
      mbContentHashCap = newCap;
    }
  }
  if (mbContentHashCount < mbContentHashCap) {
    mbContentHashes[mbContentHashCount++] = (MultiblockContentHashEntry){
        pattern, pattern->cells, pattern->cellCount, h, radius};
  }
  if (outRadius != NULL)
    *outRadius = radius;
  return h;
}

static uint64_t MultiblockComputeHash(struct World *world, int x, int y, int z,
                                      const Multiblock *pattern, int facing) {
  uint64_t h = world->seed ^ 0xB5297A4D9E3779B9ULL;
  h = MultiblockMix(h, (uint64_t)(uint32_t)x);
  h = MultiblockMix(h, (uint64_t)(uint32_t)y);
  h = MultiblockMix(h, (uint64_t)(uint32_t)z);
  h = MultiblockMix(h, (uint64_t)(uintptr_t)pattern);
  h = MultiblockMix(h, (uint64_t)pattern->cellCount);
  h = MultiblockMix(h, pattern->anyOrientation ? 1 : 0);
  h = MultiblockMix(h, pattern->ignoreFacing ? 1 : 0);
  if (!pattern->anyOrientation && !pattern->ignoreFacing)
    h = MultiblockMix(h, (uint64_t)(facing + 2));
  int radius = 0;
  h = MultiblockMix(h, MultiblockPatternContentHash(pattern, &radius));
  WORLD_LOCK(world);
  int cx0 = ChunkCoord(x - radius);
  int cx1 = ChunkCoord(x + radius);
  int cz0 = ChunkCoord(z - radius);
  int cz1 = ChunkCoord(z + radius);
  for (int cx = cx0; cx <= cx1; cx++) {
    for (int cz = cz0; cz <= cz1; cz++) {
      Chunk *chunk = ChunkMap_Find(world, cx, cz);
      uint64_t v = chunk != NULL ? (uint64_t)chunk->blockVersion ^
                                       ((uint64_t)chunk->state << 56)
                                 : 0xFFFFFFFFFFFFFFFFULL;
      v ^= (uint64_t)(uint32_t)cx * 0x9E3779B97F4A7C15ULL ^
           (uint64_t)(uint32_t)cz * 0xC2B2AE3D27D4EB4FULL;
      h = MultiblockMix(h, v);
    }
  }
  WORLD_UNLOCK(world);
  return h;
}

static bool MultiblockCacheLookup(struct World *world, int x, int y, int z,
                                  const Multiblock *pattern, uint64_t hash,
                                  MultiblockStatus *outStatus, int *outRot,
                                  bool *outFormed) {
  bool hit = false;
  WORLD_LOCK(world);
  int start = (int)(hash & (MULTIBLOCK_CACHE_SIZE - 1));
  for (int i = 0; i < 8; i++) {
    MultiblockCacheEntry *e =
        &world->mbCache[(start + i) & (MULTIBLOCK_CACHE_SIZE - 1)];
    if (!e->valid)
      break;
    if (e->x == x && e->y == y && e->z == z && e->pattern == pattern) {
      if (e->hash == hash) {
        *outStatus = (MultiblockStatus)e->status;
        *outRot = (int)e->rot;
        *outFormed = e->formed;
        hit = true;
      }
      break;
    }
  }
  WORLD_UNLOCK(world);
  return hit;
}

static void MultiblockCacheMarkFormed(struct World *world, int x, int y, int z,
                                      const Multiblock *pattern, uint64_t hash,
                                      bool formed) {
  WORLD_LOCK(world);
  int start = (int)(hash & (MULTIBLOCK_CACHE_SIZE - 1));
  for (int i = 0; i < 8; i++) {
    MultiblockCacheEntry *e =
        &world->mbCache[(start + i) & (MULTIBLOCK_CACHE_SIZE - 1)];
    if (!e->valid)
      break;
    if (e->x == x && e->y == y && e->z == z && e->pattern == pattern &&
        e->hash == hash) {
      e->formed = formed;
      break;
    }
  }
  WORLD_UNLOCK(world);
}

static void MultiblockCacheClearFormed(struct World *world, int x, int y, int z,
                                       const Multiblock *pattern) {
  WORLD_LOCK(world);
  for (int i = 0; i < MULTIBLOCK_CACHE_SIZE; i++) {
    MultiblockCacheEntry *e = &world->mbCache[i];
    if (e->valid && e->x == x && e->y == y && e->z == z &&
        e->pattern == pattern)
      e->formed = false;
  }
  WORLD_UNLOCK(world);
}

static int MultiblockCacheStore(struct World *world, int x, int y, int z,
                                const Multiblock *pattern, uint64_t hash,
                                MultiblockStatus status, int rot) {
  WORLD_LOCK(world);
  int start = (int)(hash & (MULTIBLOCK_CACHE_SIZE - 1));
  int targetIdx = start;
  for (int i = 0; i < 8; i++) {
    int idx = (start + i) & (MULTIBLOCK_CACHE_SIZE - 1);
    MultiblockCacheEntry *e = &world->mbCache[idx];
    if (!e->valid ||
        (e->x == x && e->y == y && e->z == z && e->pattern == pattern)) {
      targetIdx = idx;
      break;
    }
  }
  world->mbCache[targetIdx] = (MultiblockCacheEntry){
      x, y, z, pattern, hash, (int8_t)status, (int8_t)rot, true, false, -1};
  WORLD_UNLOCK(world);
  return targetIdx;
}

static void MultiblockCacheStoreBusHits(struct World *world, int entryIdx,
                                        int x, int y, int z,
                                        const Multiblock *pattern,
                                        uint64_t hash, const MbBusHit *hits,
                                        int hitCount) {
  if (world == NULL || hits == NULL || hitCount < 0 ||
      hitCount > MULTIBLOCK_CACHE_MAX_BUS_HITS || entryIdx < 0 ||
      entryIdx >= MULTIBLOCK_CACHE_SIZE)
    return;
  WORLD_LOCK(world);
  MultiblockCacheEntry *e = &world->mbCache[entryIdx];
  if (e->valid && e->x == x && e->y == y && e->z == z &&
      e->pattern == pattern && e->hash == hash) {
    if (world->mbCacheHits == NULL) {
      world->mbCacheHits = (MbBusHit *)calloc(
          (size_t)MULTIBLOCK_CACHE_SIZE * MULTIBLOCK_CACHE_MAX_BUS_HITS,
          sizeof(MbBusHit));
    }
    if (world->mbCacheHits != NULL) {
      memcpy(&world->mbCacheHits[(size_t)entryIdx *
                                 MULTIBLOCK_CACHE_MAX_BUS_HITS],
             hits, (size_t)hitCount * sizeof(MbBusHit));
      e->busCount = hitCount;
    }
  }
  WORLD_UNLOCK(world);
}

static int MultiblockBusLimit(const Multiblock *pattern) {
  return pattern->maxBuses > 0 ? pattern->maxBuses : 30;
}

static uint32_t MultiblockRequiredBusMask(const MachineDef *m) {
  if (m == NULL || m->multiblock == NULL)
    return 0;
  uint32_t mask = 0;
  if (m->inputSlots > 0)
    mask |= 1u << BUS_ITEM_INPUT;
  if (m->outputSlots > 0)
    mask |= 1u << BUS_ITEM_OUTPUT;
  for (int i = 0; i < m->fluidTankCount; i++) {
    if (m->fluidTanks[i].input)
      mask |= 1u << BUS_FLUID_INPUT;
    if (m->fluidTanks[i].output)
      mask |= 1u << BUS_FLUID_OUTPUT;
  }
  for (int i = 0; i < m->energyStorageCount; i++) {
    if (m->energyStorages[i].input)
      mask |= 1u << BUS_ENERGY_INPUT;
    if (m->energyStorages[i].output)
      mask |= 1u << BUS_ENERGY_OUTPUT;
  }
  if (m->kind == MACHINE_KIND_EU_CONSUMER)
    mask |= 1u << BUS_ENERGY_INPUT;
  if (m->kind == MACHINE_KIND_EU_PRODUCER)
    mask |= 1u << BUS_ENERGY_OUTPUT;
  return mask;
}

static bool MultiblockChunkLoadedNoLock(struct World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return true;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  return c != NULL && c->state != CHUNK_QUEUED;
}

static int MultiblockCountBuses(struct World *world, int x, int y, int z,
                                const Multiblock *pattern, int facing, int rot,
                                uint32_t *outMask) {
  int count = 0;
  uint32_t mask = 0;
  WORLD_LOCK(world);
  for (int i = 0; i < pattern->cellCount; i++) {
    int px, py, pz;
    Multiblock_CellPos(world, x, y, z, pattern, &pattern->cells[i], facing, rot,
                       &px, &py, &pz);
    BlockType *bt = Block_GetType((BlockId)World_GetBlockNoLock(world, px, py, pz));
    if (bt != NULL && bt->busKind != BUS_NONE) {
      count++;
      if (bt->busKind > 0 && bt->busKind < 32)
        mask |= 1u << bt->busKind;
    }
  }
  WORLD_UNLOCK(world);
  if (outMask != NULL)
    *outMask = mask;
  return count;
}

static MultiblockStatus Multiblock_MatchUncached(struct World *world, int x,
                                                 int y, int z,
                                                 const Multiblock *pattern,
                                                 int facing, int *outRot,
                                                 MbBusHit *busHits,
                                                 int *busHitCount) {
  if (outRot != NULL)
    *outRot = -1;
  if (busHitCount != NULL)
    *busHitCount = -1;
  if (!world || !pattern || (pattern->cellCount > 0 && pattern->cells == NULL))
    return MB_UNAVAILABLE;
  const MachineDef *ctrlDef =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  uint32_t requiredBuses = MultiblockRequiredBusMask(ctrlDef);
  int busLimit = MultiblockBusLimit(pattern);
  if (pattern->anyOrientation) {
    MultiblockInitRotations();
    int order[24];
    int orderN = 0;
    int storedRot =
        World_BlockStateGetInt(world, x, y, z, BLOCK_MB_ROT_KEY, -1);
    if (storedRot >= 0 && storedRot < 24)
      order[orderN++] = storedRot;
    for (int r = 0; r < 24; r++)
      if (r != storedRot)
        order[orderN++] = r;
    bool anyUnavailable = false;
    bool busCheckFailed = false;
    for (int oi = 0; oi < orderN; oi++) {
      int r = order[oi];
      bool incomplete = false;
      bool unavailable = false;
      uint32_t presentBuses = 0;
      int busCount = 0;
      int rotHits = 0;
      bool rotOverflow = false;
      int lastCx = INT_MIN, lastCz = INT_MIN;
      bool lastLoaded = false;
      WORLD_LOCK(world);
      for (int i = 0; i < pattern->cellCount; i++) {
        const MultiblockCell *cell = &pattern->cells[i];
        int px, py, pz;
        Multiblock_CellPos(world, x, y, z, pattern, cell, facing, r, &px, &py,
                           &pz);
        bool loaded;
        if (py < WORLD_HEIGHT_BASE || py >= WORLD_HEIGHT_BASE + WORLD_HEIGHT) {
          loaded = true;
        } else {
          int ccx = ChunkCoord(px), ccz = ChunkCoord(pz);
          if (ccx != lastCx || ccz != lastCz) {
            lastLoaded = MultiblockChunkLoadedNoLock(world, px, py, pz);
            lastCx = ccx;
            lastCz = ccz;
          }
          loaded = lastLoaded;
        }
        if (!loaded) {
          unavailable = true;
          continue;
        }
        BlockId actual = (BlockId)World_GetBlockNoLock(world, px, py, pz);
        if (!Multiblock_CellMatches(cell, actual) && !cell->optional) {
          incomplete = true;
          break;
        }
        BlockType *bt = Block_GetType(actual);
        if (bt != NULL && bt->busKind != BUS_NONE) {
          busCount++;
          if (bt->busKind > 0 && bt->busKind < 32)
            presentBuses |= 1u << bt->busKind;
          if (busHits != NULL) {
            if (rotHits < MULTIBLOCK_CACHE_MAX_BUS_HITS)
              busHits[rotHits] =
                  (MbBusHit){px, py, pz, actual, (uint8_t)bt->busKind};
            else
              rotOverflow = true;
            rotHits++;
          }
        }
      }
      WORLD_UNLOCK(world);
      if (!incomplete && !unavailable) {
        if (busCount <= busLimit && (requiredBuses & ~presentBuses) == 0) {
          if (outRot != NULL)
            *outRot = r;
          if (busHitCount != NULL)
            *busHitCount = rotOverflow ? -1 : rotHits;
          return MB_OK;
        }
        busCheckFailed = true;
      }
      if (unavailable)
        anyUnavailable = true;
    }
    return anyUnavailable && !busCheckFailed ? MB_UNAVAILABLE : MB_INCOMPLETE;
  }
  bool unavailable = false;
  uint32_t presentBuses = 0;
  int busCount = 0;
  int hitCount = 0;
  bool hitOverflow = false;
  int lastCx = INT_MIN, lastCz = INT_MIN;
  bool lastLoaded = false;
  WORLD_LOCK(world);
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(world, x, y, z, pattern, cell, facing, -1, &px, &py,
                       &pz);
    bool loaded;
    if (py < WORLD_HEIGHT_BASE || py >= WORLD_HEIGHT_BASE + WORLD_HEIGHT) {
      loaded = true;
    } else {
      int ccx = ChunkCoord(px), ccz = ChunkCoord(pz);
      if (ccx != lastCx || ccz != lastCz) {
        lastLoaded = MultiblockChunkLoadedNoLock(world, px, py, pz);
        lastCx = ccx;
        lastCz = ccz;
      }
      loaded = lastLoaded;
    }
    if (!loaded) {
      unavailable = true;
      continue;
    }
    BlockId actual = (BlockId)World_GetBlockNoLock(world, px, py, pz);
    if (!Multiblock_CellMatches(cell, actual) && !cell->optional) {
      WORLD_UNLOCK(world);
      return MB_INCOMPLETE;
    }
    BlockType *bt = Block_GetType(actual);
    if (bt != NULL && bt->busKind != BUS_NONE) {
      busCount++;
      if (bt->busKind > 0 && bt->busKind < 32)
        presentBuses |= 1u << bt->busKind;
      if (busHits != NULL) {
        if (hitCount < MULTIBLOCK_CACHE_MAX_BUS_HITS)
          busHits[hitCount] =
              (MbBusHit){px, py, pz, actual, (uint8_t)bt->busKind};
        else
          hitOverflow = true;
        hitCount++;
      }
    }
  }
  WORLD_UNLOCK(world);
  if (unavailable)
    return MB_UNAVAILABLE;
  if (busCount > busLimit || (requiredBuses & ~presentBuses) != 0)
    return MB_INCOMPLETE;
  if (busHitCount != NULL)
    *busHitCount = hitOverflow ? -1 : hitCount;
  return MB_OK;
}

static MultiblockStatus Multiblock_MatchEx(struct World *world, int x, int y,
                                           int z, const Multiblock *pattern,
                                           int *outRot, bool *outFormed,
                                           uint64_t *outHash) {
  if (outRot != NULL)
    *outRot = -1;
  if (outFormed != NULL)
    *outFormed = false;
  if (outHash != NULL)
    *outHash = 0;
  if (!world || !pattern || (pattern->cellCount > 0 && pattern->cells == NULL))
    return MB_UNAVAILABLE;
  int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                   ? World_GetBlockFacing(world, x, y, z)
                   : 0;
  uint64_t hash = MultiblockComputeHash(world, x, y, z, pattern, facing);
  if (outHash != NULL)
    *outHash = hash;
  MultiblockStatus cachedStatus;
  int cachedRot;
  bool cachedFormed = false;
  if (MultiblockCacheLookup(world, x, y, z, pattern, hash, &cachedStatus,
                            &cachedRot, &cachedFormed)) {
    if (outRot != NULL)
      *outRot = cachedRot;
    if (outFormed != NULL)
      *outFormed = cachedFormed;
    return cachedStatus;
  }
  MbBusHit busHits[MULTIBLOCK_CACHE_MAX_BUS_HITS];
  int busHitCount = -1;
  MultiblockStatus status = Multiblock_MatchUncached(
      world, x, y, z, pattern, facing, outRot, busHits, &busHitCount);
  int entryIdx = MultiblockCacheStore(world, x, y, z, pattern, hash, status,
                                      outRot != NULL ? *outRot : -1);
  if (status == MB_OK && busHitCount >= 0)
    MultiblockCacheStoreBusHits(world, entryIdx, x, y, z, pattern, hash,
                                busHits, busHitCount);
  return status;
}

static MultiblockStatus Multiblock_Match(struct World *world, int x, int y,
                                         int z, const Multiblock *pattern,
                                         int *outRot) {
  return Multiblock_MatchEx(world, x, y, z, pattern, outRot, NULL, NULL);
}

MultiblockStatus Multiblock_Check(struct World *world, int x, int y, int z,
                                  const Multiblock *pattern) {
  return Multiblock_Match(world, x, y, z, pattern, NULL);
}

static bool Multiblock_FormMatched(struct World *world, int x, int y, int z,
                                   const Multiblock *pattern, int matchedRot) {
  if (!world || !pattern)
    return false;
  int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                   ? World_GetBlockFacing(world, x, y, z)
                   : INT32_MIN;
  for (int i = 0; i < pattern->cellCount; i++) {
    int px, py, pz;
    if (!MultiblockCellLinkable(world, x, y, z, pattern, &pattern->cells[i],
                                facing, matchedRot, &px, &py, &pz))
      continue;
    int cx, cy, cz;
    if (World_GetBlockController(world, px, py, pz, &cx, &cy, &cz) &&
        (cx != x || cy != y || cz != z))
      return false;
  }
  if (Multiblock_IsFormed(world, x, y, z)) {
    bool sameOrientation = false;
    if (pattern->anyOrientation) {
      int32_t storedRot =
          World_BlockStateGetInt(world, x, y, z, BLOCK_MB_ROT_KEY, -1);
      sameOrientation = storedRot == matchedRot;
    } else {
      int32_t storedFacing = World_BlockStateGetInt(
          world, x, y, z, BLOCK_MB_FACING_KEY, INT32_MIN);
      sameOrientation = storedFacing == World_GetBlockFacing(world, x, y, z);
    }
    if (sameOrientation) {
      bool allLinked = true;
      for (int i = 0; i < pattern->cellCount; i++) {
        int px, py, pz;
        if (!MultiblockCellLinkable(world, x, y, z, pattern, &pattern->cells[i],
                                    facing, matchedRot, &px, &py, &pz))
          continue;
        int cx, cy, cz;
        if (!World_GetBlockController(world, px, py, pz, &cx, &cy, &cz) ||
            cx != x || cy != y || cz != z) {
          allLinked = false;
          break;
        }
      }
      if (allLinked)
        return true;
    }
  }
  MultiblockUnlinkOwn(world, x, y, z, pattern);
  for (int i = 0; i < pattern->cellCount; i++) {
    int px, py, pz;
    if (!MultiblockCellLinkable(world, x, y, z, pattern, &pattern->cells[i],
                                facing, matchedRot, &px, &py, &pz))
      continue;
    World_SetBlockController(world, px, py, pz, x, y, z);
  }
  World_BlockStateSetInt(world, x, y, z, BLOCK_MB_FACING_KEY,
                         World_GetBlockFacing(world, x, y, z));
  World_BlockStateSetInt(world, x, y, z, BLOCK_MB_ROT_KEY, matchedRot);
  World_BlockStateSetInt(world, x, y, z, BLOCK_MB_FORMED_KEY, 1);
  return true;
}

bool Multiblock_Form(struct World *world, int x, int y, int z,
                     const Multiblock *pattern) {
  if (!world || !pattern)
    return false;
  int matchedRot = -1;
  bool formedBefore = false;
  uint64_t hash = 0;
  if (Multiblock_MatchEx(world, x, y, z, pattern, &matchedRot, &formedBefore,
                         &hash) != MB_OK)
    return false;
  if (formedBefore)
    return true;
  bool formed = Multiblock_FormMatched(world, x, y, z, pattern, matchedRot);
  MultiblockCacheMarkFormed(world, x, y, z, pattern, hash, formed);
  return formed;
}

static bool Multiblock_InvalidateEx(struct World *world, int x, int y, int z,
                                    const Multiblock *pattern,
                                    bool writeFormedFlag,
                                    const Multiblock *exceptPattern,
                                    int exceptRot) {
  if (!world || !pattern)
    return false;
  MultiblockUnlinkOwnEx(world, x, y, z, pattern, exceptPattern, exceptRot);
  if (writeFormedFlag)
    World_BlockStateSetInt(world, x, y, z, BLOCK_MB_FORMED_KEY, 0);
  MultiblockCacheClearFormed(world, x, y, z, pattern);
  return true;
}

bool Multiblock_Invalidate(struct World *world, int x, int y, int z,
                           const Multiblock *pattern) {
  return Multiblock_InvalidateEx(world, x, y, z, pattern, true, NULL, -1);
}

bool Multiblock_IsFormed(struct World *world, int x, int y, int z) {
  if (!world)
    return false;
  return World_BlockStateGetInt(world, x, y, z, BLOCK_MB_FORMED_KEY, 0) != 0;
}

bool Multiblock_TickValidate(struct World *world, int x, int y, int z,
                             const Multiblock *pattern) {
  if (!world || !pattern)
    return false;
  int matchedRot = -1;
  bool formedBefore = false;
  uint64_t hash = 0;
  MultiblockStatus status = Multiblock_MatchEx(
      world, x, y, z, pattern, &matchedRot, &formedBefore, &hash);
  if (status == MB_OK) {
    if (formedBefore)
      return true;
    bool formed = Multiblock_FormMatched(world, x, y, z, pattern, matchedRot);
    MultiblockCacheMarkFormed(world, x, y, z, pattern, hash, formed);
    return formed;
  }
  if (status == MB_INCOMPLETE) {
    Multiblock_Invalidate(world, x, y, z, pattern);
    return false;
  }
  return Multiblock_IsFormed(world, x, y, z);
}

bool Multiblock_TickValidateSetEx(struct World *world, int x, int y, int z,
                                  const MultiblockSet *set,
                                  struct BlockState *state,
                                  const Multiblock **outPattern, int *outRot) {
  if (outPattern != NULL)
    *outPattern = NULL;
  if (outRot != NULL)
    *outRot = -1;
  if (!world || !set || set->patternCount <= 0 || set->patterns == NULL)
    return false;
  int okIndex = -1;
  int okRot = -1;
  bool okFormed = false;
  uint64_t okHash = 0;
  bool allIncomplete = true;
  for (int i = 0; i < set->patternCount; i++) {
    int rot = -1;
    bool formedBefore = false;
    uint64_t hash = 0;
    MultiblockStatus status = Multiblock_MatchEx(
        world, x, y, z, &set->patterns[i], &rot, &formedBefore, &hash);
    if (status == MB_OK && okIndex < 0) {
      okIndex = i;
      okRot = rot;
      okFormed = formedBefore;
      okHash = hash;
      break;
    }
    if (status != MB_INCOMPLETE)
      allIncomplete = false;
  }
  bool formed;
  bool determined = true;
  if (okIndex >= 0) {
    if (outPattern != NULL)
      *outPattern = &set->patterns[okIndex];
    if (outRot != NULL)
      *outRot = okRot;
    if (okFormed) {
      formed = true;
    } else {
      for (int i = 0; i < set->patternCount; i++) {
        if (i == okIndex)
          continue;
        if (Multiblock_Check(world, x, y, z, &set->patterns[i]) ==
            MB_INCOMPLETE)
          Multiblock_InvalidateEx(world, x, y, z, &set->patterns[i],
                                  state == NULL, &set->patterns[okIndex],
                                  okRot);
      }
      formed = Multiblock_FormMatched(world, x, y, z, &set->patterns[okIndex],
                                      okRot);
      MultiblockCacheMarkFormed(world, x, y, z, &set->patterns[okIndex], okHash,
                                formed);
    }
  } else if (allIncomplete) {
    for (int i = 0; i < set->patternCount; i++)
      Multiblock_InvalidateEx(world, x, y, z, &set->patterns[i], state == NULL,
                              NULL, -1);
    formed = false;
  } else {
    determined = false;
    formed = state != NULL
                 ? BlockState_GetInt(state, BLOCK_MB_FORMED_KEY, 0) != 0
                 : Multiblock_IsFormed(world, x, y, z);
  }
  if (determined && state != NULL) {
    BlockState_SetInt(state, BLOCK_MB_FORMED_KEY, formed ? 1 : 0);
    if (formed) {
      BlockState_SetInt(state, BLOCK_MB_FACING_KEY,
                        World_GetBlockFacing(world, x, y, z));
      BlockState_SetInt(
          state, BLOCK_MB_ROT_KEY,
          World_BlockStateGetInt(world, x, y, z, BLOCK_MB_ROT_KEY, -1));
    }
  }
  return formed;
}

bool Multiblock_TickValidateSet(struct World *world, int x, int y, int z,
                                const MultiblockSet *set,
                                struct BlockState *state) {
  return Multiblock_TickValidateSetEx(world, x, y, z, set, state, NULL, NULL);
}

static bool MultiblockStacksCompatible(ItemStack dst, ItemStack src) {
  return ItemStack_CanMergeStack(&dst, &src);
}

typedef struct {
  BlockState *ctrl;
  const MachineDef *ctrlDef;
  const MachineDef *busDef;
} MultiblockPumpUd;

static void MultiblockPumpItemsInEdit(BlockState *bus, void *ud) {
  MultiblockPumpUd *p = (MultiblockPumpUd *)ud;
  BlockState *ctrl = p->ctrl;
  const MachineDef *ctrlDef = p->ctrlDef;
  for (int bs = 0; bs < p->busDef->slotCount && bs < bus->slotCount; bs++) {
    ItemStack src = bus->slots[bs];
    if (src.count == 0 || src.id == ITEM_NONE)
      continue;
    uint32_t maxStack = (uint32_t)ItemStack_Max(src.id);
    if (maxStack == 0)
      continue;
    for (int pass = 0; pass < 2; pass++) {
      if (src.count == 0)
        break;
      for (int cs = 0; cs < ctrlDef->slotCount && cs < ctrl->slotCount; cs++) {
        bool auxTagged = ctrlDef->slots[cs].role == MACHINE_SLOT_AUX &&
                         ctrlDef->slots[cs].acceptTag != NULL;
        if (pass == 0 && !auxTagged)
          continue;
        if (pass == 1 && auxTagged)
          continue;
        if (ctrlDef->slots[cs].role == MACHINE_SLOT_OUTPUT)
          continue;
        ItemStack dst = ctrl->slots[cs];
        if (!MultiblockStacksCompatible(dst, src))
          continue;
        U128 space =
            (U128)maxStack > dst.count ? (U128)maxStack - dst.count : 0;
        U128 move = src.count < space ? src.count : space;
        if (move == 0)
          continue;
        if (!Machine_SlotAccept(ctrlDef, cs, src.id, move))
          continue;
        ItemStack_MergeStack(&dst, &src, move);
        ctrl->slots[cs] = dst;
        bus->slots[bs] = src;
        if (src.count == 0)
          break;
      }
    }
  }
}

static void MultiblockPumpItemsIn(struct World *world, int bx, int by, int bz,
                                  BlockState *ctrl, const MachineDef *ctrlDef) {
  const MachineDef *busDef =
      Block_GetMachineDef((BlockId)World_GetBlock(world, bx, by, bz));
  if (busDef == NULL)
    return;
  MultiblockPumpUd ud = {ctrl, ctrlDef, busDef};
  World_BlockStateEdit(world, bx, by, bz, MultiblockPumpItemsInEdit, &ud);
}

static void MultiblockPumpItemsOutEdit(BlockState *bus, void *ud) {
  MultiblockPumpUd *p = (MultiblockPumpUd *)ud;
  BlockState *ctrl = p->ctrl;
  const MachineDef *ctrlDef = p->ctrlDef;
  for (int cs = 0; cs < ctrlDef->slotCount && cs < ctrl->slotCount; cs++) {
    if (ctrlDef->slots[cs].role != MACHINE_SLOT_OUTPUT)
      continue;
    ItemStack src = ctrl->slots[cs];
    if (src.count == 0 || src.id == ITEM_NONE)
      continue;
    uint32_t maxStack = (uint32_t)ItemStack_Max(src.id);
    if (maxStack == 0)
      continue;
    for (int bs = 0; bs < p->busDef->slotCount && bs < bus->slotCount; bs++) {
      ItemStack dst = bus->slots[bs];
      if (!MultiblockStacksCompatible(dst, src))
        continue;
      U128 space = (U128)maxStack > dst.count ? (U128)maxStack - dst.count : 0;
      U128 move = src.count < space ? src.count : space;
      if (move == 0)
        continue;
      ItemStack_MergeStack(&dst, &src, move);
      ctrl->slots[cs] = src;
      bus->slots[bs] = dst;
      if (src.count == 0)
        break;
    }
  }
}

static void MultiblockPumpItemsOut(struct World *world, int bx, int by, int bz,
                                   BlockState *ctrl,
                                   const MachineDef *ctrlDef) {
  const MachineDef *busDef =
      Block_GetMachineDef((BlockId)World_GetBlock(world, bx, by, bz));
  if (busDef == NULL)
    return;
  MultiblockPumpUd ud = {ctrl, ctrlDef, busDef};
  World_BlockStateEdit(world, bx, by, bz, MultiblockPumpItemsOutEdit, &ud);
}

int Multiblock_BusHits(struct World *world, int x, int y, int z,
                       const Multiblock *pattern, int rot, MbBusHit *out,
                       int cap) {
  if (world == NULL || pattern == NULL || out == NULL || cap <= 0)
    return -1;
  int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                   ? World_GetBlockFacing(world, x, y, z)
                   : 0;
  uint64_t hash = MultiblockComputeHash(world, x, y, z, pattern, facing);
  int n = -1;
  WORLD_LOCK(world);
  int start = (int)(hash & (MULTIBLOCK_CACHE_SIZE - 1));
  for (int i = 0; i < 8; i++) {
    int idx = (start + i) & (MULTIBLOCK_CACHE_SIZE - 1);
    MultiblockCacheEntry *e = &world->mbCache[idx];
    if (!e->valid)
      break;
    if (e->x == x && e->y == y && e->z == z && e->pattern == pattern) {
      if (e->hash == hash && e->status == MB_OK && e->rot == rot &&
          e->busCount >= 0 && e->busCount <= cap &&
          world->mbCacheHits != NULL) {
        memcpy(out,
               &world->mbCacheHits[(size_t)idx *
                                   MULTIBLOCK_CACHE_MAX_BUS_HITS],
               (size_t)e->busCount * sizeof(MbBusHit));
        n = e->busCount;
      }
      break;
    }
  }
  WORLD_UNLOCK(world);
  return n;
}

bool Multiblock_PumpBusesEx(struct World *world, int x, int y, int z,
                            const Multiblock *pattern, int matchedRot,
                            struct BlockState *ctrlState) {
  if (!world || !pattern || ctrlState == NULL)
    return false;
  const MachineDef *ctrlDef =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  if (ctrlDef == NULL)
    return false;
  int patternIndex = -1;
  if (ctrlDef->multiblock != NULL)
    for (int i = 0; i < ctrlDef->multiblock->patternCount; i++)
      if (&ctrlDef->multiblock->patterns[i] == pattern) {
        patternIndex = i;
        break;
      }
  BlockState_SetInt(ctrlState, BLOCK_MB_PATTERN_KEY, patternIndex);
  BlockState_SetInt(ctrlState, BLOCK_MB_ROT_KEY, matchedRot);
  int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                   ? World_GetBlockFacing(world, x, y, z)
                   : INT32_MIN;
  int outputTier = -1;
  uint64_t amps[VOLT_COUNT] = {0};
  int providenceGrade = 0;
  int parallelMax = 0;
  MbBusHit stackHits[32];
  MbBusHit *hits = stackHits;
  int hitCount = 0;
  int hitCap = (int)(sizeof(stackHits) / sizeof(stackHits[0]));
  int cachedHits = Multiblock_BusHits(
      world, x, y, z, pattern, matchedRot, stackHits, hitCap);
  if (cachedHits >= 0) {
    hitCount = cachedHits;
  } else {
  WORLD_LOCK(world);
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(world, x, y, z, pattern, cell, facing, matchedRot, &px,
                       &py, &pz);
    BlockId bid = (BlockId)World_GetBlockNoLock(world, px, py, pz);
    if (bid == BLOCK_AIR)
      continue;
    BlockType *bt = Block_GetType(bid);
    if (bt == NULL || bt->busKind == BUS_NONE)
      continue;
    if (hitCount >= hitCap) {
      int newCap = hitCap * 2;
      MbBusHit *next = (MbBusHit *)malloc((size_t)newCap * sizeof(MbBusHit));
      if (next == NULL)
        break;
      memcpy(next, hits, (size_t)hitCount * sizeof(MbBusHit));
      if (hits != stackHits)
        free(hits);
      hits = next;
      hitCap = newCap;
    }
    hits[hitCount++] = (MbBusHit){px, py, pz, bid, (uint8_t)bt->busKind};
  }
  WORLD_UNLOCK(world);
  }
  for (int i = 0; i < hitCount; i++) {
    MbBusHit *h = &hits[i];
    switch (h->busKind) {
    case BUS_ITEM_INPUT:
      MultiblockPumpItemsIn(world, h->x, h->y, h->z, ctrlState, ctrlDef);
      break;
    case BUS_ITEM_OUTPUT:
      MultiblockPumpItemsOut(world, h->x, h->y, h->z, ctrlState, ctrlDef);
      break;
    case BUS_PARALLEL: {
      const MachineDef *busDef = Block_GetMachineDef(h->bid);
      if (busDef != NULL && busDef->parallelCapacity > parallelMax)
        parallelMax = busDef->parallelCapacity;
      break;
    }
    case BUS_PROVIDENCE: {
      ItemStack core = {0};
      if (World_BlockStateGetSlot(world, h->x, h->y, h->z, 0, &core) &&
          core.id != ITEM_NONE && core.count > 0) {
        Item *ci = Item_Get(core.id);
        if (ci != NULL) {
          int coreGrade = Providence_GradeFromName(ci->name);
          if (coreGrade > providenceGrade)
            providenceGrade = coreGrade;
        }
      }
      break;
    }
    default:
      break;
    }
    if (h->busKind == BUS_ENERGY_INPUT) {
      const MachineDef *busDef = Block_GetMachineDef(h->bid);
      if (busDef != NULL && busDef->voltageTier < VOLT_COUNT) {
        int t = (int)busDef->voltageTier;
        uint64_t eu = VoltageTier_EuPerTick((VoltageTier)t);
        uint64_t mr = busDef->energyStorages[0].maxReceive;
        uint64_t a = eu > 0 && mr > 0 ? (mr + eu - 1) / eu : 1;
        if (a < 1)
          a = 1;
        amps[t] = amps[t] > UINT64_MAX - a ? UINT64_MAX : amps[t] + a;
      }
    } else if (h->busKind == BUS_ENERGY_OUTPUT) {
      const MachineDef *busDef = Block_GetMachineDef(h->bid);
      if (busDef != NULL && (int)busDef->voltageTier > outputTier)
        outputTier = (int)busDef->voltageTier;
    }
  }
  if (hits != stackHits)
    free(hits);
  for (int t = 0; t + 1 < VOLT_COUNT; t++) {
    uint64_t carries = amps[t] / 4;
    if (carries == 0)
      continue;
    amps[t] %= 4;
    uint64_t add = carries > UINT64_MAX / 2 ? UINT64_MAX : carries * 2;
    amps[t + 1] =
        amps[t + 1] > UINT64_MAX - add ? UINT64_MAX : amps[t + 1] + add;
  }
  int inputTier = -1;
  for (int t = VOLT_COUNT - 1; t >= 0; t--)
    if (amps[t] >= 2) {
      inputTier = t;
      break;
    }
  int energyTier = inputTier > outputTier ? inputTier : outputTier;
  BlockState_SetInt(ctrlState, BLOCK_MB_TIER_KEY,
                    energyTier >= 0 ? energyTier : (int)ctrlDef->voltageTier);
  BlockState_SetInt(ctrlState, BLOCK_MB_PROVIDENCE_KEY, providenceGrade);
  BlockState_SetInt(ctrlState, BLOCK_MB_PARALLEL_KEY, parallelMax);
  BlockState_SetInt(ctrlState, BLOCK_MB_PERFECT_OC_KEY,
                    pattern->perfectOverclock ? 1 : 0);
  return true;
}

typedef void (*MultiblockEnergyCellFn)(struct World *world, int x, int y,
                                       int z, BlockState *state, void *user);

static void MultiblockForEachEnergyCell(struct World *world, int x, int y,
                                        int z, BlockState *ctrlState,
                                        int busKind,
                                        MultiblockEnergyCellFn fn,
                                        void *user) {
  if (world == NULL || ctrlState == NULL || fn == NULL)
    return;
  const MachineDef *ctrlDef =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  if (ctrlDef == NULL || ctrlDef->multiblock == NULL)
    return;
  int patternIndex = BlockState_GetInt(ctrlState, BLOCK_MB_PATTERN_KEY, -1);
  if (patternIndex < 0 || patternIndex >= ctrlDef->multiblock->patternCount)
    return;
  const Multiblock *pattern = &ctrlDef->multiblock->patterns[patternIndex];
  int rot = BlockState_GetInt(ctrlState, BLOCK_MB_ROT_KEY, -1);
  int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                   ? World_GetBlockFacing(world, x, y, z)
                   : INT32_MIN;
  MbBusHit hits[MULTIBLOCK_CACHE_MAX_BUS_HITS];
  int hitCount = Multiblock_BusHits(world, x, y, z, pattern, rot, hits,
                                    MULTIBLOCK_CACHE_MAX_BUS_HITS);
  if (hitCount >= 0) {
    for (int i = 0; i < hitCount; i++) {
      if (hits[i].busKind != busKind)
        continue;
      BlockState *st = World_GetBlockState(world, hits[i].x, hits[i].y,
                                           hits[i].z);
      if (st != NULL)
        fn(world, hits[i].x, hits[i].y, hits[i].z, st, user);
    }
    return;
  }
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(world, x, y, z, pattern, cell, facing, rot, &px, &py,
                       &pz);
    BlockId bid = (BlockId)World_GetBlock(world, px, py, pz);
    BlockType *bt = Block_GetType(bid);
    if (bt == NULL || bt->busKind != busKind)
      continue;
    BlockState *st = World_GetBlockState(world, px, py, pz);
    if (st != NULL)
      fn(world, px, py, pz, st, user);
  }
}

typedef struct {
  U128 total;
  U128 limit;
} MultiblockEnergyCtx;

static void MultiblockEnergyAvailableCell(struct World *world, int x, int y,
                                          int z, BlockState *state,
                                          void *user) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  MultiblockEnergyCtx *ctx = user;
  if (state->energyCount > 0)
    ctx->total = U128_Add(ctx->total, state->energy[0].amount);
}

static void MultiblockEnergyReceiveCell(struct World *world, int x, int y,
                                        int z, BlockState *state,
                                        void *user) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  MultiblockEnergyCtx *ctx = user;
  if (state->energyCount > 0)
    ctx->total = U128_Add(ctx->total, state->energy[0].maxReceive);
}

static void MultiblockEnergyPayCell(struct World *world, int x, int y, int z,
                                    BlockState *state, void *user) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  MultiblockEnergyCtx *ctx = user;
  if (state->energyCount <= 0 || ctx->limit == 0)
    return;
  BlockEnergyStorage *e = &state->energy[0];
  U128 take = e->amount < ctx->limit ? e->amount : ctx->limit;
  e->amount -= take;
  ctx->limit -= take;
  ctx->total = U128_Add(ctx->total, take);
}

static void MultiblockEnergyAddCell(struct World *world, int x, int y, int z,
                                    BlockState *state, void *user) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  MultiblockEnergyCtx *ctx = user;
  if (state->energyCount <= 0 || ctx->limit == 0)
    return;
  BlockEnergyStorage *e = &state->energy[0];
  U128 space = e->capacity > e->amount ? e->capacity - e->amount : 0;
  U128 add = space < ctx->limit ? space : ctx->limit;
  e->amount += add;
  ctx->limit -= add;
  ctx->total = U128_Add(ctx->total, add);
}

static void MultiblockEnergySpaceCell(struct World *world, int x, int y, int z,
                                      BlockState *state, void *user) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  MultiblockEnergyCtx *ctx = user;
  if (state->energyCount > 0) {
    BlockEnergyStorage *e = &state->energy[0];
    U128 space = e->capacity > e->amount ? e->capacity - e->amount : 0;
    ctx->total = U128_Add(ctx->total, space);
  }
}

typedef struct {
  uint32_t total;
  uint32_t limit;
  FluidId id;
} MultiblockFluidCtx;

static void MultiblockFluidSpaceCell(struct World *world, int x, int y, int z,
                                     BlockState *state, void *user) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  MultiblockFluidCtx *ctx = user;
  if (state->fluidCount <= 0)
    return;
  BlockFluidTank *t = &state->fluids[0];
  uint32_t space = t->capacity > t->amount ? t->capacity - t->amount : 0;
  ctx->total += space;
}

static void MultiblockFluidAddCell(struct World *world, int x, int y, int z,
                                   BlockState *state, void *user) {
  (void)world;
  (void)x;
  (void)y;
  (void)z;
  MultiblockFluidCtx *ctx = user;
  if (state->fluidCount <= 0 || ctx->limit == 0)
    return;
  BlockFluidTank *t = &state->fluids[0];
  if (t->amount > 0 && t->id != ctx->id)
    return;
  uint32_t space = t->capacity > t->amount ? t->capacity - t->amount : 0;
  uint32_t add = space < ctx->limit ? space : ctx->limit;
  if (add == 0)
    return;
  t->id = ctx->id;
  t->amount += add;
  ctx->limit -= add;
  ctx->total += add;
}

U128 Multiblock_EnergyAvailable(struct World *world, int x, int y, int z,
                                BlockState *ctrlState) {
  MultiblockEnergyCtx ctx = {0};
  MultiblockForEachEnergyCell(world, x, y, z, ctrlState, BUS_ENERGY_INPUT,
                              MultiblockEnergyAvailableCell, &ctx);
  return ctx.total;
}

U128 Multiblock_EnergyReceive(struct World *world, int x, int y, int z,
                              BlockState *ctrlState) {
  MultiblockEnergyCtx ctx = {0};
  MultiblockForEachEnergyCell(world, x, y, z, ctrlState, BUS_ENERGY_INPUT,
                              MultiblockEnergyReceiveCell, &ctx);
  return ctx.total;
}

U128 Multiblock_PayEnergy(struct World *world, int x, int y, int z,
                          BlockState *ctrlState, U128 amount) {
  U128 available = Multiblock_EnergyAvailable(world, x, y, z, ctrlState);
  if (available < amount)
    return 0;
  MultiblockEnergyCtx ctx = {.limit = amount};
  MultiblockForEachEnergyCell(world, x, y, z, ctrlState, BUS_ENERGY_INPUT,
                              MultiblockEnergyPayCell, &ctx);
  return ctx.total;
}

U128 Multiblock_AddEnergy(struct World *world, int x, int y, int z,
                          BlockState *ctrlState, U128 amount) {
  MultiblockEnergyCtx ctx = {.limit = amount};
  MultiblockForEachEnergyCell(world, x, y, z, ctrlState, BUS_ENERGY_OUTPUT,
                              MultiblockEnergyAddCell, &ctx);
  return ctx.total;
}

U128 Multiblock_EnergySpace(struct World *world, int x, int y, int z,
                            BlockState *ctrlState) {
  MultiblockEnergyCtx ctx = {0};
  MultiblockForEachEnergyCell(world, x, y, z, ctrlState, BUS_ENERGY_OUTPUT,
                              MultiblockEnergySpaceCell, &ctx);
  return ctx.total;
}

uint32_t Multiblock_FluidSpace(struct World *world, int x, int y, int z,
                               BlockState *ctrlState) {
  MultiblockFluidCtx ctx = {0};
  MultiblockForEachEnergyCell(world, x, y, z, ctrlState, BUS_FLUID_OUTPUT,
                              MultiblockFluidSpaceCell, &ctx);
  return ctx.total;
}

uint32_t Multiblock_AddFluid(struct World *world, int x, int y, int z,
                             BlockState *ctrlState, FluidId id,
                             uint32_t amount) {
  MultiblockFluidCtx ctx = {.limit = amount, .id = id};
  MultiblockForEachEnergyCell(world, x, y, z, ctrlState, BUS_FLUID_OUTPUT,
                              MultiblockFluidAddCell, &ctx);
  return ctx.total;
}

bool Multiblock_PumpBuses(struct World *world, int x, int y, int z,
                          const MultiblockSet *set,
                          struct BlockState *ctrlState) {
  if (!world || !set || set->patterns == NULL || ctrlState == NULL)
    return false;
  for (int i = 0; i < set->patternCount; i++) {
    int rot = -1;
    if (Multiblock_MatchEx(world, x, y, z, &set->patterns[i], &rot, NULL,
                           NULL) == MB_OK)
      return Multiblock_PumpBusesEx(world, x, y, z, &set->patterns[i], rot,
                                    ctrlState);
  }
  return false;
}

const char *Multiblock_BusKindName(int busKind) {
  switch (busKind) {
  case BUS_ITEM_INPUT:
    return "Item Input Bus";
  case BUS_ITEM_OUTPUT:
    return "Item Output Bus";
  case BUS_FLUID_INPUT:
    return "Fluid Input Hatch";
  case BUS_FLUID_OUTPUT:
    return "Fluid Output Hatch";
  case BUS_ENERGY_INPUT:
    return "Energy Input Hatch";
  case BUS_ENERGY_OUTPUT:
    return "Energy Output Hatch";
  case BUS_PROVIDENCE:
    return "Providence Hatch";
  case BUS_PARALLEL:
    return "Parallel Hatch";
  default:
    return "bus";
  }
}

static void MultiblockDescribeCell(const MultiblockCell *cell, char *out,
                                   size_t outSize) {
  if (cell->busKind != BUS_NONE) {
    snprintf(out, outSize, "%s", Multiblock_BusKindName(cell->busKind));
    return;
  }
  if (cell->anyOfCount > 0 && cell->anyOf != NULL) {
    out[0] = '\0';
    for (int i = 0; i < cell->anyOfCount; i++) {
      BlockType *bt = Block_GetType(cell->anyOf[i]);
      const char *name = bt != NULL && bt->name != NULL ? bt->name : "?";
      size_t len = strlen(out);
      if (len > 0 && len + 1 < outSize)
        snprintf(out + len, outSize - len, " or ");
      len = strlen(out);
      if (len < outSize)
        snprintf(out + len, outSize - len, "%s", name);
    }
    return;
  }
  if (cell->name != NULL) {
    if (cell->resolved && cell->resolvedId != BLOCK_AIR &&
        cell->resolvedId != MB_ANY_BLOCK) {
      BlockType *bt = Block_GetType(cell->resolvedId);
      if (bt != NULL && bt->name != NULL) {
        snprintf(out, outSize, "%s", bt->name);
        return;
      }
    }
    snprintf(out, outSize, "%s", cell->name);
    return;
  }
  if (cell->id == MB_ANY_BLOCK) {
    snprintf(out, outSize, "any block");
    return;
  }
  if (cell->id == BLOCK_AIR) {
    snprintf(out, outSize, "empty");
    return;
  }
  BlockType *bt = Block_GetType(cell->id);
  snprintf(out, outSize, "%s", bt != NULL && bt->name != NULL ? bt->name : "?");
}

bool Multiblock_BestView(struct World *world, int x, int y, int z,
                         const MultiblockSet *set,
                         const Multiblock **outPattern, int *outRot,
                         int *outFacing) {
  if (!world || !set || set->patterns == NULL || set->patternCount <= 0)
    return false;
  bool found = false;
  int bestMismatches = 0;
  bool bestBusOver = false;
  const Multiblock *bestPattern = NULL;
  int bestRot = -1;
  int bestFacing = INT32_MIN;
  for (int pi = 0; pi < set->patternCount; pi++) {
    const Multiblock *pattern = &set->patterns[pi];
    int facing = (!pattern->anyOrientation && !pattern->ignoreFacing)
                     ? World_GetBlockFacing(world, x, y, z)
                     : INT32_MIN;
    if (pattern->anyOrientation)
      MultiblockInitRotations();
    int rotCount = pattern->anyOrientation ? 24 : 1;
    for (int ri = 0; ri < rotCount; ri++) {
      int rot = pattern->anyOrientation ? ri : -1;
      int mismatches = 0;
      int busCount = 0;
      for (int i = 0; i < pattern->cellCount; i++) {
        const MultiblockCell *cell = &pattern->cells[i];
        int px, py, pz;
        Multiblock_CellPos(world, x, y, z, pattern, cell, facing, rot, &px, &py,
                           &pz);
        bool loaded = MultiblockChunkLoaded(world, px, py, pz);
        BlockId actual = BLOCK_AIR;
        if (loaded) {
          actual = (BlockId)World_GetBlock(world, px, py, pz);
          BlockType *bt = Block_GetType(actual);
          if (bt != NULL && bt->busKind != BUS_NONE)
            busCount++;
        }
        if ((!loaded || !Multiblock_CellMatches(cell, actual)) &&
            !cell->optional)
          mismatches++;
      }
      int limit = MultiblockBusLimit(pattern);
      bool busOver = busCount > limit;
      bool better = !found || mismatches < bestMismatches ||
                    (mismatches == bestMismatches && busOver && !bestBusOver);
      if (better) {
        found = true;
        bestMismatches = mismatches;
        bestBusOver = busOver;
        bestPattern = pattern;
        bestRot = rot;
        bestFacing = facing;
      }
    }
  }
  if (!found)
    return false;
  if (outPattern != NULL)
    *outPattern = bestPattern;
  if (outRot != NULL)
    *outRot = bestRot;
  if (outFacing != NULL)
    *outFacing = bestFacing;
  return true;
}

bool Multiblock_ExplainIncomplete(struct World *world, int x, int y, int z,
                                  const MultiblockSet *set, char *out,
                                  size_t outSize) {
  if (!world || !set || set->patterns == NULL || set->patternCount <= 0 ||
      out == NULL || outSize == 0)
    return false;
  out[0] = '\0';
  const Multiblock *pattern = NULL;
  int rot = -1;
  int facing = INT32_MIN;
  if (!Multiblock_BestView(world, x, y, z, set, &pattern, &rot, &facing))
    return false;
  int mismatches = 0;
  int busCount = 0;
  const MultiblockCell *firstCell = NULL;
  BlockId firstActual = BLOCK_AIR;
  bool firstUnavailable = false;
  int firstDx = 0, firstDy = 0, firstDz = 0;
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    Multiblock_CellPos(world, x, y, z, pattern, cell, facing, rot, &px, &py,
                       &pz);
    bool loaded = MultiblockChunkLoaded(world, px, py, pz);
    BlockId actual = BLOCK_AIR;
    if (loaded) {
      actual = (BlockId)World_GetBlock(world, px, py, pz);
      BlockType *bt = Block_GetType(actual);
      if (bt != NULL && bt->busKind != BUS_NONE)
        busCount++;
    }
    bool bad = !loaded || !Multiblock_CellMatches(cell, actual);
    if (bad && !cell->optional) {
      mismatches++;
      if (firstCell == NULL) {
        firstCell = cell;
        firstActual = actual;
        firstUnavailable = !loaded;
        firstDx = px - x;
        firstDy = py - y;
        firstDz = pz - z;
      }
    }
  }
  int limit = MultiblockBusLimit(pattern);
  bool busOver = busCount > limit;
  uint32_t presentBuses = 0;
  MultiblockCountBuses(world, x, y, z, pattern, facing, rot, &presentBuses);
  const MachineDef *ctrlDef =
      Block_GetMachineDef((BlockId)World_GetBlock(world, x, y, z));
  uint32_t missingBuses =
      MultiblockRequiredBusMask(ctrlDef) & ~presentBuses;
  if (mismatches == 0 && !busOver && missingBuses == 0)
    return false;
  if (mismatches == 0 && busOver) {
    snprintf(out, outSize, "Too many buses (%d/%d)", busCount, limit);
    return true;
  }
  if (mismatches == 0 && missingBuses != 0) {
    for (int k = 1; k < 32; k++) {
      if (missingBuses & (1u << k)) {
        snprintf(out, outSize, "Missing %s", Multiblock_BusKindName(k));
        return true;
      }
    }
  }
  if (firstUnavailable) {
    snprintf(out, outSize, "Structure extends into an unloaded chunk");
    return true;
  }
  if (firstCell != NULL) {
    char expected[96];
    MultiblockDescribeCell(firstCell, expected, sizeof(expected));
    const char *actualName = "air";
    if (firstActual != BLOCK_AIR) {
      BlockType *bt = Block_GetType(firstActual);
      if (bt != NULL && bt->name != NULL)
        actualName = bt->name;
    }
    snprintf(out, outSize, "Expected %s at %+d,%+d,%+d, found %s", expected,
             firstDx, firstDy, firstDz, actualName);
    return true;
  }
  return false;
}

#define MB_DUMP_LEGEND_MAX 64

typedef struct {
  char key[160];
  char ch;
} MultiblockDumpLegend;

static char MultiblockDumpLegendChar(int index) {
  static const char chars[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
  int n = (int)sizeof(chars) - 1;
  return index < n ? chars[index] : '?';
}

static void MultiblockDumpKey(const MultiblockCell *cell, char *out,
                              size_t cap) {
  char desc[128];
  MultiblockDescribeCell(cell, desc, sizeof(desc));
  snprintf(out, cap, "%s%s", desc, cell->optional ? " (optional)" : "");
}

void Multiblock_DumpSet(const MultiblockSet *set, const char *title,
                        FILE *out) {
  if (set == NULL || set->patterns == NULL || set->patternCount <= 0 ||
      out == NULL)
    return;
  fprintf(out, "%s: %d pattern(s)\n", title != NULL ? title : "Multiblock",
          set->patternCount);
  for (int pi = 0; pi < set->patternCount; pi++) {
    const Multiblock *pattern = &set->patterns[pi];
    if (pattern->cellCount <= 0)
      continue;
    int minX = pattern->cells[0].dx, maxX = minX;
    int minY = pattern->cells[0].dy, maxY = minY;
    int minZ = pattern->cells[0].dz, maxZ = minZ;
    for (int i = 1; i < pattern->cellCount; i++) {
      int dx = pattern->cells[i].dx, dy = pattern->cells[i].dy,
          dz = pattern->cells[i].dz;
      if (dx < minX)
        minX = dx;
      if (dx > maxX)
        maxX = dx;
      if (dy < minY)
        minY = dy;
      if (dy > maxY)
        maxY = dy;
      if (dz < minZ)
        minZ = dz;
      if (dz > maxZ)
        maxZ = dz;
    }
    fprintf(out,
            "pattern %d: %d cells  ignoreFacing=%s anyOrientation=%s "
            "maxBuses=%d\n",
            pi, pattern->cellCount, pattern->ignoreFacing ? "yes" : "no",
            pattern->anyOrientation ? "yes" : "no",
            pattern->maxBuses > 0 ? pattern->maxBuses : 30);
    MultiblockDumpLegend legend[MB_DUMP_LEGEND_MAX];
    int legendCount = 0;
    for (int i = 0; i < pattern->cellCount; i++) {
      char key[160];
      MultiblockDumpKey(&pattern->cells[i], key, sizeof(key));
      int found = -1;
      for (int k = 0; k < legendCount; k++)
        if (strcmp(legend[k].key, key) == 0) {
          found = k;
          break;
        }
      if (found < 0 && legendCount < MB_DUMP_LEGEND_MAX) {
        snprintf(legend[legendCount].key, sizeof(legend[0].key), "%s", key);
        legend[legendCount].ch = MultiblockDumpLegendChar(legendCount);
        legendCount++;
      }
    }
    for (int k = 0; k < legendCount; k++)
      fprintf(out, "  %c = %s\n", legend[k].ch, legend[k].key);
    for (int y = maxY; y >= minY; y--) {
      fprintf(out, "  y=%+d\n", y);
      for (int z = minZ; z <= maxZ; z++) {
        fprintf(out, "    ");
        for (int x = minX; x <= maxX; x++) {
          char ch = ' ';
          for (int i = 0; i < pattern->cellCount; i++) {
            const MultiblockCell *cell = &pattern->cells[i];
            if (cell->dx != x || cell->dy != y || cell->dz != z)
              continue;
            char key[160];
            MultiblockDumpKey(cell, key, sizeof(key));
            for (int k = 0; k < legendCount; k++)
              if (strcmp(legend[k].key, key) == 0) {
                ch = legend[k].ch;
                break;
              }
            break;
          }
          fputc(ch, out);
        }
        fputc('\n', out);
      }
    }
  }
}
