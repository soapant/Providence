#include "multiblock.h"
#include <limits.h>
#include "world_internal.h"

static bool MultiblockChunkLoaded(struct World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return true;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = c != NULL && c->state != CHUNK_QUEUED;
  WORLD_UNLOCK(world);
  return ok;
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

static void MultiblockCellPos(struct World *world, int x, int y, int z,
                              const Multiblock *pattern,
                              const MultiblockCell *cell, int facingOverride,
                              int rotOverride, int *outX, int *outY,
                              int *outZ) {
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

static bool MultiblockCellMatches(const MultiblockCell *cell, BlockId actual) {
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
  if (cell->name != NULL) {
    MultiblockCell *mc = (MultiblockCell *)cell;
    if (!mc->resolved) {
      BlockId id = Block_FromName(mc->name);
      if (id == BLOCK_AIR)
        return false;
      mc->resolvedId = id;
      mc->resolved = true;
    }
    return actual == mc->resolvedId;
  }
  if (cell->id == MB_ANY_BLOCK)
    return actual != BLOCK_AIR;
  return actual == cell->id;
}

static bool MultiblockCellLinkable(struct World *world, int x, int y, int z,
                                   const Multiblock *pattern,
                                   const MultiblockCell *cell, int facingOverride,
                                   int rotOverride, int *outX, int *outY,
                                   int *outZ) {
  int px, py, pz;
  MultiblockCellPos(world, x, y, z, pattern, cell, facingOverride, rotOverride,
                    &px, &py, &pz);
  if (px == x && py == y && pz == z)
    return false;
  BlockId actual = (BlockId)World_GetBlock(world, px, py, pz);
  if (actual == BLOCK_AIR)
    return false;
  if (!MultiblockCellMatches(cell, actual))
    return false;
  *outX = px;
  *outY = py;
  *outZ = pz;
  return true;
}

static void MultiblockUnlinkOwn(struct World *world, int x, int y, int z,
                                const Multiblock *pattern) {
  int storedFacing = World_BlockStateGetInt(world, x, y, z, BLOCK_MB_FACING_KEY,
                                            INT32_MIN);
  int storedRot = World_BlockStateGetInt(world, x, y, z, BLOCK_MB_ROT_KEY, -1);
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    MultiblockCellPos(world, x, y, z, pattern, cell, storedFacing, storedRot,
                      &px, &py, &pz);
    if (px == x && py == y && pz == z)
      continue;
    int cx, cy, cz;
    if (World_GetBlockController(world, px, py, pz, &cx, &cy, &cz) &&
        cx == x && cy == y && cz == z)
      World_ClearBlockController(world, px, py, pz);
  }
}

static uint64_t MultiblockMix(uint64_t h, uint64_t v) {
  return h ^ (v + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2));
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
                             (int)cell->resolvedId ^ cell->anyOfCount * 2654435761u);
    if (cell->optional)
      cellHash ^= 0x9E3779B97F4A7C15ULL;
    h = MultiblockMix(h, cellHash);
  }
  WORLD_LOCK(world);
  int cx0 = ChunkCoord(x - radius);
  int cx1 = ChunkCoord(x + radius);
  int cz0 = ChunkCoord(z - radius);
  int cz1 = ChunkCoord(z + radius);
  for (int cx = cx0; cx <= cx1; cx++) {
    for (int cz = cz0; cz <= cz1; cz++) {
      Chunk *chunk = ChunkMap_Find(world, cx, cz);
      uint64_t v = chunk != NULL ? (uint64_t)chunk->blockVersion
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

static void MultiblockCacheStore(struct World *world, int x, int y, int z,
                                 const Multiblock *pattern, uint64_t hash,
                                 MultiblockStatus status, int rot) {
  WORLD_LOCK(world);
  int start = (int)(hash & (MULTIBLOCK_CACHE_SIZE - 1));
  MultiblockCacheEntry *target = &world->mbCache[start];
  for (int i = 0; i < 8; i++) {
    MultiblockCacheEntry *e =
        &world->mbCache[(start + i) & (MULTIBLOCK_CACHE_SIZE - 1)];
    if (!e->valid || (e->x == x && e->y == y && e->z == z &&
                      e->pattern == pattern)) {
      target = e;
      break;
    }
  }
  *target = (MultiblockCacheEntry){x, y, z, pattern, hash, (int8_t)status,
                                   (int8_t)rot, true};
  WORLD_UNLOCK(world);
}

static MultiblockStatus Multiblock_MatchUncached(struct World *world, int x,
                                                 int y, int z,
                                                 const Multiblock *pattern,
                                                 int facing, int *outRot) {
  if (outRot != NULL)
    *outRot = -1;
  if (!world || !pattern || (pattern->cellCount > 0 && pattern->cells == NULL))
    return MB_UNAVAILABLE;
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
    int lastCx = INT_MIN, lastCz = INT_MIN;
    bool lastLoaded = false;
    for (int oi = 0; oi < orderN; oi++) {
      int r = order[oi];
      bool incomplete = false;
      bool unavailable = false;
      for (int i = 0; i < pattern->cellCount; i++) {
        const MultiblockCell *cell = &pattern->cells[i];
        int px, py, pz;
        MultiblockCellPos(world, x, y, z, pattern, cell, facing, r, &px, &py,
                          &pz);
        bool loaded;
        if (py < WORLD_HEIGHT_BASE || py >= WORLD_HEIGHT_BASE + WORLD_HEIGHT) {
          loaded = true;
        } else {
          int ccx = ChunkCoord(px), ccz = ChunkCoord(pz);
          if (ccx != lastCx || ccz != lastCz) {
            lastLoaded = MultiblockChunkLoaded(world, px, py, pz);
            lastCx = ccx;
            lastCz = ccz;
          }
          loaded = lastLoaded;
        }
        if (!loaded) {
          unavailable = true;
          continue;
        }
        BlockId actual = (BlockId)World_GetBlock(world, px, py, pz);
        if (!MultiblockCellMatches(cell, actual) && !cell->optional) {
          incomplete = true;
          break;
        }
      }
      if (!incomplete && !unavailable) {
        if (outRot != NULL)
          *outRot = r;
        return MB_OK;
      }
      if (unavailable)
        anyUnavailable = true;
    }
    return anyUnavailable ? MB_UNAVAILABLE : MB_INCOMPLETE;
  }
  bool unavailable = false;
  int lastCx = INT_MIN, lastCz = INT_MIN;
  bool lastLoaded = false;
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    MultiblockCellPos(world, x, y, z, pattern, cell, facing, -1, &px, &py,
                      &pz);
    bool loaded;
    if (py < WORLD_HEIGHT_BASE || py >= WORLD_HEIGHT_BASE + WORLD_HEIGHT) {
      loaded = true;
    } else {
      int ccx = ChunkCoord(px), ccz = ChunkCoord(pz);
      if (ccx != lastCx || ccz != lastCz) {
        lastLoaded = MultiblockChunkLoaded(world, px, py, pz);
        lastCx = ccx;
        lastCz = ccz;
      }
      loaded = lastLoaded;
    }
    if (!loaded) {
      unavailable = true;
      continue;
    }
    BlockId actual = (BlockId)World_GetBlock(world, px, py, pz);
    if (!MultiblockCellMatches(cell, actual) && !cell->optional)
      return MB_INCOMPLETE;
  }
  if (unavailable)
    return MB_UNAVAILABLE;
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
  MultiblockStatus status =
      Multiblock_MatchUncached(world, x, y, z, pattern, facing, outRot);
  MultiblockCacheStore(world, x, y, z, pattern, hash, status,
                       outRot != NULL ? *outRot : -1);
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
      sameOrientation =
          storedFacing == World_GetBlockFacing(world, x, y, z);
    }
    if (sameOrientation) {
      bool allLinked = true;
      for (int i = 0; i < pattern->cellCount; i++) {
        int px, py, pz;
        if (!MultiblockCellLinkable(world, x, y, z, pattern,
                                    &pattern->cells[i], facing, matchedRot,
                                    &px, &py, &pz))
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

bool Multiblock_Invalidate(struct World *world, int x, int y, int z,
                           const Multiblock *pattern) {
  if (!world || !pattern)
    return false;
  MultiblockUnlinkOwn(world, x, y, z, pattern);
  World_BlockStateSetInt(world, x, y, z, BLOCK_MB_FORMED_KEY, 0);
  MultiblockCacheClearFormed(world, x, y, z, pattern);
  return true;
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
  MultiblockStatus status = Multiblock_MatchEx(world, x, y, z, pattern,
                                               &matchedRot, &formedBefore,
                                               &hash);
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

bool Multiblock_TickValidateSet(struct World *world, int x, int y, int z,
                                const MultiblockSet *set,
                                struct BlockState *state) {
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
    MultiblockStatus status = Multiblock_MatchEx(world, x, y, z,
                                                  &set->patterns[i], &rot,
                                                  &formedBefore, &hash);
    if (status == MB_OK && okIndex < 0) {
      okIndex = i;
      okRot = rot;
      okFormed = formedBefore;
      okHash = hash;
    }
    if (status != MB_INCOMPLETE)
      allIncomplete = false;
  }
  bool formed;
  bool determined = true;
  if (okIndex >= 0) {
    if (okFormed) {
      formed = true;
    } else {
      for (int i = 0; i < set->patternCount; i++) {
        if (i == okIndex)
          continue;
        if (Multiblock_Check(world, x, y, z, &set->patterns[i]) ==
            MB_INCOMPLETE)
          Multiblock_Invalidate(world, x, y, z, &set->patterns[i]);
      }
      formed = Multiblock_FormMatched(world, x, y, z, &set->patterns[okIndex],
                                      okRot);
      MultiblockCacheMarkFormed(world, x, y, z, &set->patterns[okIndex],
                                 okHash, formed);
    }
  } else if (allIncomplete) {
    for (int i = 0; i < set->patternCount; i++)
      Multiblock_Invalidate(world, x, y, z, &set->patterns[i]);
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
      BlockState_SetInt(state, BLOCK_MB_ROT_KEY,
                        World_BlockStateGetInt(world, x, y, z, BLOCK_MB_ROT_KEY,
                                               -1));
    }
  }
  return formed;
}
