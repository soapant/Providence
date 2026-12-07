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

static void MultiblockCellPos(struct World *world, int x, int y, int z,
                              const Multiblock *pattern,
                              const MultiblockCell *cell, int facingOverride,
                              int *outX, int *outY, int *outZ) {
  int dx = cell->dx;
  int dz = cell->dz;
  if (!pattern->ignoreFacing) {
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
  *outY = y + cell->dy;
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
  if (cell->id == MB_ANY_BLOCK)
    return actual != BLOCK_AIR;
  return actual == cell->id;
}

static bool MultiblockCellLinkable(struct World *world, int x, int y, int z,
                                   const Multiblock *pattern,
                                   const MultiblockCell *cell, int *outX,
                                   int *outY, int *outZ) {
  int px, py, pz;
  MultiblockCellPos(world, x, y, z, pattern, cell, INT32_MIN, &px, &py, &pz);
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
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    MultiblockCellPos(world, x, y, z, pattern, cell, storedFacing, &px, &py,
                      &pz);
    if (px == x && py == y && pz == z)
      continue;
    int cx, cy, cz;
    if (World_GetBlockController(world, px, py, pz, &cx, &cy, &cz) &&
        cx == x && cy == y && cz == z)
      World_ClearBlockController(world, px, py, pz);
  }
}

MultiblockStatus Multiblock_Check(struct World *world, int x, int y, int z,
                                  const Multiblock *pattern) {
  if (!world || !pattern || (pattern->cellCount > 0 && pattern->cells == NULL))
    return MB_UNAVAILABLE;
  bool unavailable = false;
  for (int i = 0; i < pattern->cellCount; i++) {
    const MultiblockCell *cell = &pattern->cells[i];
    int px, py, pz;
    MultiblockCellPos(world, x, y, z, pattern, cell, INT32_MIN, &px, &py, &pz);
    if (!MultiblockChunkLoaded(world, px, py, pz)) {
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

bool Multiblock_Form(struct World *world, int x, int y, int z,
                     const Multiblock *pattern) {
  if (!world || !pattern)
    return false;
  if (Multiblock_Check(world, x, y, z, pattern) != MB_OK)
    return false;
  for (int i = 0; i < pattern->cellCount; i++) {
    int px, py, pz;
    if (!MultiblockCellLinkable(world, x, y, z, pattern, &pattern->cells[i],
                                &px, &py, &pz))
      continue;
    int cx, cy, cz;
    if (World_GetBlockController(world, px, py, pz, &cx, &cy, &cz) &&
        (cx != x || cy != y || cz != z))
      return false;
  }
  int32_t storedFacing = World_BlockStateGetInt(world, x, y, z, BLOCK_MB_FACING_KEY,
                                                INT32_MIN);
  if (Multiblock_IsFormed(world, x, y, z) &&
      storedFacing == World_GetBlockFacing(world, x, y, z)) {
    bool allLinked = true;
    for (int i = 0; i < pattern->cellCount; i++) {
      int px, py, pz;
      if (!MultiblockCellLinkable(world, x, y, z, pattern, &pattern->cells[i],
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
  MultiblockUnlinkOwn(world, x, y, z, pattern);
  for (int i = 0; i < pattern->cellCount; i++) {
    int px, py, pz;
    if (!MultiblockCellLinkable(world, x, y, z, pattern, &pattern->cells[i],
                                &px, &py, &pz))
      continue;
    World_SetBlockController(world, px, py, pz, x, y, z);
  }
  World_BlockStateSetInt(world, x, y, z, BLOCK_MB_FACING_KEY,
                         World_GetBlockFacing(world, x, y, z));
  World_BlockStateSetInt(world, x, y, z, BLOCK_MB_FORMED_KEY, 1);
  return true;
}

bool Multiblock_Invalidate(struct World *world, int x, int y, int z,
                           const Multiblock *pattern) {
  if (!world || !pattern)
    return false;
  MultiblockUnlinkOwn(world, x, y, z, pattern);
  World_BlockStateSetInt(world, x, y, z, BLOCK_MB_FORMED_KEY, 0);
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
  MultiblockStatus status = Multiblock_Check(world, x, y, z, pattern);
  if (status == MB_OK)
    return Multiblock_Form(world, x, y, z, pattern);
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
  bool allIncomplete = true;
  for (int i = 0; i < set->patternCount; i++) {
    MultiblockStatus status = Multiblock_Check(world, x, y, z, &set->patterns[i]);
    if (status == MB_OK && okIndex < 0)
      okIndex = i;
    if (status != MB_INCOMPLETE)
      allIncomplete = false;
  }
  bool formed;
  bool determined = true;
  if (okIndex >= 0) {
    for (int i = 0; i < set->patternCount; i++) {
      if (i == okIndex)
        continue;
      if (Multiblock_Check(world, x, y, z, &set->patterns[i]) == MB_INCOMPLETE)
        Multiblock_Invalidate(world, x, y, z, &set->patterns[i]);
    }
    formed = Multiblock_Form(world, x, y, z, &set->patterns[okIndex]);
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
    if (formed)
      BlockState_SetInt(state, BLOCK_MB_FACING_KEY,
                        World_GetBlockFacing(world, x, y, z));
  }
  return formed;
}
