#include "world_internal.h"
#include "machines.h"

void BlockStateFree(BlockState *st) {
  if (st == NULL)
    return;
  free(st->slots);
  free(st->kv);
  free(st->fluids);
  free(st->energy);
  free(st);
}

size_t BlockStateIndex(int lx, int ly, int lz) {
  return ((size_t)lx * WORLD_HEIGHT + (size_t)ly) * CHUNK_SIZE + (size_t)lz;
}

static bool WorldYInRange(int y) {
  return y >= WORLD_HEIGHT_BASE && y < WORLD_HEIGHT_BASE + WORLD_HEIGHT;
}

static BlockState **ChunkStatesEnsure(Chunk *c) {
  if (c == NULL)
    return NULL;
  if (c->states == NULL)
    c->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE,
                       sizeof(BlockState *));
  return c->states;
}

void World_ClearBlockStateLocked(Chunk *c, int lx, int ly, int lz) {
  if (c->states == NULL)
    return;
  size_t idx = BlockStateIndex(lx, ly, lz);
  BlockStateFree(c->states[idx]);
  c->states[idx] = NULL;
}

BlockState *World_GetBlockState(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return NULL;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  BlockState *out = NULL;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL)
    out = c->states[BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE,
                                    LocalCoord(z))];
  WORLD_UNLOCK(world);
  return out;
}

BlockState *World_EnsureBlockState(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return NULL;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  BlockState *out = NULL;
  if (c != NULL && c->state != CHUNK_QUEUED) {
    if (c->states == NULL)
      c->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE,
                         sizeof(BlockState *));
    if (c->states != NULL) {
      size_t idx =
          BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
      if (c->states[idx] == NULL)
        c->states[idx] = calloc(1, sizeof(BlockState));
      out = c->states[idx];
    }
  }
  WORLD_UNLOCK(world);
  return out;
}

void World_ClearBlockState(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state != CHUNK_QUEUED)
    World_ClearBlockStateLocked(c, LocalCoord(x), y - WORLD_HEIGHT_BASE,
                                LocalCoord(z));
  WORLD_UNLOCK(world);
}

bool World_BlockStateSetInt(World *world, int x, int y, int z, const char *key,
                            int32_t value) {
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    ok = BlockState_SetInt(c->states[idx], key, value);
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_FilterModeGet(World *world, int x, int y, int z) {
  return World_BlockStateGetInt(world, x, y, z, BLOCK_FILTER_MODE_KEY, 0) != 0;
}

bool World_FilterModeSet(World *world, int x, int y, int z, bool blacklist) {
  return World_BlockStateSetInt(world, x, y, z, BLOCK_FILTER_MODE_KEY,
                                blacklist ? 1 : 0);
}

uint32_t World_FilterGet(World *world, int x, int y, int z, bool fluid,
                         int slot) {
  const char *key = Block_FilterSlotKey(slot);
  BlockState *st = World_GetBlockState(world, x, y, z);
  if (key == NULL || st == NULL)
    return 0;
  return fluid ? (uint32_t)BlockState_GetFluid(st, key, FLUID_NONE)
               : (uint32_t)BlockState_GetItem(st, key, ITEM_NONE);
}

bool World_FilterSet(World *world, int x, int y, int z, bool fluid, int slot,
                     uint32_t id) {
  const char *key = Block_FilterSlotKey(slot);
  BlockState *st = World_EnsureBlockState(world, x, y, z);
  if (key == NULL || st == NULL)
    return false;
  if (id == 0)
    return BlockState_Clear(st, key);
  return fluid ? BlockState_SetFluid(st, key, (FluidId)id)
               : BlockState_SetItem(st, key, (ItemId)id);
}

bool BlockState_FilterAllows(BlockState *state, bool fluid, uint32_t id) {
  if (state == NULL || id == 0)
    return true;
  bool any = false;
  bool listed = false;
  for (int i = 0; i < BLOCK_FILTER_SLOTS; i++) {
    const char *key = Block_FilterSlotKey(i);
    uint32_t v = fluid ? (uint32_t)BlockState_GetFluid(state, key, FLUID_NONE)
                       : (uint32_t)BlockState_GetItem(state, key, ITEM_NONE);
    if (v == 0)
      continue;
    any = true;
    if (v == id) {
      listed = true;
      break;
    }
  }
  if (!any)
    return true;
  bool blacklist = BlockState_GetInt(state, BLOCK_FILTER_MODE_KEY, 0) != 0;
  return blacklist ? !listed : listed;
}

bool World_FilterAllows(World *world, int x, int y, int z, bool fluid,
                        uint32_t id) {
  return BlockState_FilterAllows(World_GetBlockState(world, x, y, z), fluid,
                                 id);
}

int World_FaceMode(World *world, int x, int y, int z) {
  return (int)World_BlockStateGetInt(world, x, y, z, BLOCK_FACE_MODE_KEY, 0);
}

int World_FaceOff(World *world, int x, int y, int z) {
  return (int)World_BlockStateGetInt(world, x, y, z, BLOCK_FACE_OFF_KEY, 0);
}

bool World_SetFaceMode(World *world, int x, int y, int z, int mode, int off) {
  bool ok = World_BlockStateSetInt(world, x, y, z, BLOCK_FACE_MODE_KEY, mode);
  ok = World_BlockStateSetInt(world, x, y, z, BLOCK_FACE_OFF_KEY, off) && ok;
  if (ok)
    World_MarkDirty(world, x, y, z);
  return ok;
}

bool World_CycleFaceMode(World *world, int x, int y, int z, BlockDir face) {
  if (world == NULL || face < 0 || face >= BLOCK_DIR_COUNT)
    return false;
  int mode = World_FaceMode(world, x, y, z);
  int off = World_FaceOff(world, x, y, z);
  int bit = 1 << (int)face;
  if (off & bit) {
    off &= ~bit;
    mode &= ~bit;
  } else if (mode & bit) {
    off |= bit;
    mode &= ~bit;
  } else {
    mode |= bit;
  }
  return World_SetFaceMode(world, x, y, z, mode, off);
}

int32_t World_BlockStateGetInt(World *world, int x, int y, int z,
                               const char *key, int32_t fallback) {
  if (!WorldYInRange(y))
    return fallback;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  int32_t out = fallback;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    out = BlockState_GetInt(st, key, fallback);
  }
  WORLD_UNLOCK(world);
  return out;
}

static BlockState *WorldStateAtLocked(World *world, int x, int y, int z) {
  if (!WorldYInRange(y))
    return NULL;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c == NULL || c->state == CHUNK_QUEUED || c->states == NULL)
    return NULL;
  return c->states[BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE,
                                   LocalCoord(z))];
}

bool World_BlockStateReadController(World *world, int x, int y, int z,
                                    int *outX, int *outY, int *outZ,
                                    int32_t *outCtrlId, int32_t *outFormed,
                                    int *outCtrlHasMarkers) {
  if (outCtrlId)
    *outCtrlId = BLOCK_AIR;
  if (outFormed)
    *outFormed = 0;
  if (outCtrlHasMarkers)
    *outCtrlHasMarkers = 0;
  if (!world)
    return false;
  WORLD_LOCK(world);
  BlockState *st = WorldStateAtLocked(world, x, y, z);
  int32_t cx = INT32_MIN, cy = INT32_MIN, cz = INT32_MIN;
  int32_t ctrlId = BLOCK_AIR;
  bool hasId = false;
  if (st != NULL) {
    for (int i = 0; i < st->kvCount; i++) {
      BlockKV *e = &st->kv[i];
      if (e->type != BLOCK_KV_INT)
        continue;
      if (cx == INT32_MIN &&
          strncmp(e->key, BLOCK_CTRL_X_KEY, BLOCK_KV_KEY_MAX) == 0)
        cx = e->i;
      else if (cy == INT32_MIN &&
               strncmp(e->key, BLOCK_CTRL_Y_KEY, BLOCK_KV_KEY_MAX) == 0)
        cy = e->i;
      else if (cz == INT32_MIN &&
               strncmp(e->key, BLOCK_CTRL_Z_KEY, BLOCK_KV_KEY_MAX) == 0)
        cz = e->i;
      else if (!hasId &&
               strncmp(e->key, BLOCK_CTRL_ID_KEY, BLOCK_KV_KEY_MAX) == 0) {
        ctrlId = e->i;
        hasId = true;
      }
    }
  }
  bool has = cx != INT32_MIN && cy != INT32_MIN && cz != INT32_MIN;
  if (has) {
    if (outX)
      *outX = (int)cx;
    if (outY)
      *outY = (int)cy;
    if (outZ)
      *outZ = (int)cz;
    if (outCtrlId)
      *outCtrlId = ctrlId;
    BlockState *cst = WorldStateAtLocked(world, (int)cx, (int)cy, (int)cz);
    if (cst != NULL) {
      bool mcx = false, mcy = false, mcz = false;
      int32_t formed = 0;
      for (int i = 0; i < cst->kvCount; i++) {
        BlockKV *e = &cst->kv[i];
        if (e->type != BLOCK_KV_INT)
          continue;
        if (!mcx && strncmp(e->key, BLOCK_CTRL_X_KEY, BLOCK_KV_KEY_MAX) == 0)
          mcx = true;
        else if (!mcy &&
                 strncmp(e->key, BLOCK_CTRL_Y_KEY, BLOCK_KV_KEY_MAX) == 0)
          mcy = true;
        else if (!mcz &&
                 strncmp(e->key, BLOCK_CTRL_Z_KEY, BLOCK_KV_KEY_MAX) == 0)
          mcz = true;
        else if (strncmp(e->key, BLOCK_MB_FORMED_KEY, BLOCK_KV_KEY_MAX) == 0)
          formed = e->i;
      }
      if (outCtrlHasMarkers)
        *outCtrlHasMarkers = (mcx && mcy && mcz) ? 1 : 0;
      if (outFormed)
        *outFormed = formed;
    }
  }
  WORLD_UNLOCK(world);
  return has;
}

int World_GetBlockFacing(World *world, int x, int y, int z) {
  return BlockFacing_Normalize(
      (int)World_BlockStateGetInt(world, x, y, z, BLOCK_FACING_KEY, 0));
}

void World_SetBlockFacing(World *world, int x, int y, int z, int facing) {
  World_BlockStateSetInt(world, x, y, z, BLOCK_FACING_KEY,
                         BlockFacing_Normalize(facing));
  World_MarkDirty(world, x, y, z);
}

bool World_BlockStateEnsureSlots(World *world, int x, int y, int z, int count) {
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    ok = BlockState_EnsureSlots(c->states[idx], count);
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateGetSlot(World *world, int x, int y, int z, int slot,
                             ItemStack *out) {
  if (out != NULL)
    *out = (ItemStack){0};
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st != NULL && slot >= 0 && slot < st->slotCount) {
      if (out)
        *out = st->slots[slot];
      ok = true;
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateSetSlot(World *world, int x, int y, int z, int slot,
                             ItemStack stack) {
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    BlockState *st = c->states[idx];
    if (slot >= 0) {
      while (st->slotCount <= slot) {
        if (BlockState_AddSlot(st, 0, 0) == NULL)
          break;
      }
      if (slot < st->slotCount) {
        st->slots[slot] = stack;
        st->version++;
        ok = true;
      }
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

int World_BlockStateSlotCount(World *world, int x, int y, int z) {
  if (!WorldYInRange(y))
    return 0;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  int out = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st != NULL)
      out = st->slotCount;
  }
  WORLD_UNLOCK(world);
  return out;
}

bool World_BlockStateSetProgress(World *world, int x, int y, int z,
                                 int progress) {
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    c->states[idx]->progress = progress;
    c->states[idx]->version++;
    ok = true;
  }
  WORLD_UNLOCK(world);
  return ok;
}

int World_BlockStateGetProgress(World *world, int x, int y, int z) {
  if (!WorldYInRange(y))
    return 0;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  int out = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st != NULL)
      out = st->progress;
  }
  WORLD_UNLOCK(world);
  return out;
}

bool BlockStateEnsureFluids(BlockState *st, int count) {
  if (st == NULL || count < 0)
    return false;
  if (count <= st->fluidCount)
    return true;
  BlockFluidTank *grown =
      realloc(st->fluids, (size_t)count * sizeof(BlockFluidTank));
  if (grown == NULL)
    return false;
  for (int i = st->fluidCount; i < count; i++)
    grown[i] = (BlockFluidTank){0};
  st->fluids = grown;
  st->fluidCount = count;
  st->fluidCap = count;
  st->version++;
  return true;
}

bool BlockStateEnsureKV(BlockState *st, int count) {
  if (st == NULL || count < 0)
    return false;
  if (count <= st->kvCap)
    return true;
  BlockKV *grown = realloc(st->kv, (size_t)count * sizeof(BlockKV));
  if (grown == NULL)
    return false;
  for (int i = st->kvCap; i < count; i++)
    memset(&grown[i], 0, sizeof(BlockKV));
  st->kv = grown;
  st->kvCap = count;
  st->version++;
  return true;
}

bool BlockStateEnsureEnergy(BlockState *st, int count) {
  if (st == NULL || count < 0)
    return false;
  if (count <= st->energyCount)
    return true;
  BlockEnergyStorage *grown =
      realloc(st->energy, (size_t)count * sizeof(BlockEnergyStorage));
  if (grown == NULL)
    return false;
  for (int i = st->energyCount; i < count; i++)
    grown[i] = (BlockEnergyStorage){0};
  st->energy = grown;
  st->energyCount = count;
  st->energyCap = count;
  st->version++;
  return true;
}

bool World_BlockStateEnsureFluids(World *world, int x, int y, int z,
                                  int count) {
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    ok = BlockStateEnsureFluids(c->states[idx], count);
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateGetFluid(World *world, int x, int y, int z, int tank,
                              FluidStack *out, U128 *capacity) {
  if (out != NULL)
    *out = (FluidStack){0, 0};
  if (capacity != NULL)
    *capacity = 0;
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st != NULL && tank >= 0 && tank < st->fluidCount) {
      if (out)
        *out = (FluidStack){st->fluids[tank].id, st->fluids[tank].amount};
      if (capacity)
        *capacity = st->fluids[tank].capacity;
      ok = true;
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateSetFluid(World *world, int x, int y, int z, int tank,
                              FluidId id, U128 amount, U128 capacity) {
  if (tank < 0 || !WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    BlockState *st = c->states[idx];
    BlockStateEnsureFluids(st, tank + 1);
    BlockFluidTank *t = &st->fluids[tank];
    t->id = id;
    t->amount = amount;
    t->capacity = capacity;
    if (t->amount == 0)
      t->id = FLUID_NONE;
    if (t->capacity > 0 && t->amount > t->capacity)
      t->amount = t->capacity;
    st->version++;
    ok = true;
  }
  WORLD_UNLOCK(world);
  return ok;
}

U128 World_BlockStateAddFluid(World *world, int x, int y, int z, int tank,
                              FluidId id, U128 amount) {
  if (id == FLUID_NONE || amount == 0 || tank < 0 || !WorldYInRange(y))
    return 0;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  U128 moved = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    BlockState *st = c->states[idx];
    BlockStateEnsureFluids(st, tank + 1);
    BlockFluidTank *t = &st->fluids[tank];
    if (t->capacity > 0 &&
        (t->id == FLUID_NONE || t->amount == 0 || t->id == id)) {
      U128 space = t->capacity > t->amount ? t->capacity - t->amount : 0;
      moved = amount < space ? amount : space;
      if (moved > 0) {
        t->id = id;
        t->amount += moved;
      }
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

U128 World_BlockStateRemoveFluid(World *world, int x, int y, int z, int tank,
                                 FluidId id, U128 amount) {
  if (amount == 0 || tank < 0 || !WorldYInRange(y))
    return 0;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  U128 moved = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st != NULL && tank < st->fluidCount) {
      BlockFluidTank *t = &st->fluids[tank];
      if (t->amount > 0 && (id == FLUID_NONE || t->id == id)) {
        moved = amount < t->amount ? amount : t->amount;
        t->amount -= moved;
        if (t->amount == 0)
          t->id = FLUID_NONE;
      }
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

bool World_BlockStateEnsureEnergy(World *world, int x, int y, int z,
                                  int count) {
  if (!WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED) {
    if (c->states == NULL)
      c->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE,
                         sizeof(BlockState *));
    if (c->states != NULL) {
      size_t idx =
          BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
      if (c->states[idx] == NULL)
        c->states[idx] = calloc(1, sizeof(BlockState));
      ok = BlockStateEnsureEnergy(c->states[idx], count);
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateGetEnergy(World *world, int x, int y, int z, int storage,
                               U128 *amount, U128 *capacity) {
  return World_BlockStateGetEnergyEx(world, x, y, z, storage, amount, capacity,
                                     NULL, NULL);
}

bool World_BlockStateGetEnergyEx(World *world, int x, int y, int z, int storage,
                                 U128 *amount, U128 *capacity, U128 *maxReceive,
                                 U128 *maxExtract) {
  if (amount)
    *amount = 0;
  if (capacity)
    *capacity = 0;
  if (maxReceive)
    *maxReceive = 0;
  if (maxExtract)
    *maxExtract = 0;
  if (storage < 0 || !WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st && storage < st->energyCount) {
      if (amount)
        *amount = st->energy[storage].amount;
      if (capacity)
        *capacity = st->energy[storage].capacity;
      if (maxReceive)
        *maxReceive = st->energy[storage].maxReceive;
      if (maxExtract)
        *maxExtract = st->energy[storage].maxExtract;
      ok = true;
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateSetEnergyEx(World *world, int x, int y, int z, int storage,
                                 U128 amount, U128 capacity, U128 maxReceive,
                                 U128 maxExtract) {
  if (storage < 0 || !WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED) {
    if (c->states == NULL)
      c->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE,
                         sizeof(BlockState *));
    if (c->states != NULL) {
      size_t idx =
          BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
      if (c->states[idx] == NULL)
        c->states[idx] = calloc(1, sizeof(BlockState));
      BlockState *st = c->states[idx];
      BlockStateEnsureEnergy(st, storage + 1);
      BlockEnergyStorage *e = &st->energy[storage];
      e->amount = amount;
      e->capacity = capacity;
      e->maxReceive = maxReceive;
      e->maxExtract = maxExtract;
      if (e->capacity > 0 && e->amount > e->capacity)
        e->amount = e->capacity;
      st->version++;
      ok = true;
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateSetEnergy(World *world, int x, int y, int z, int storage,
                               U128 amount, U128 capacity) {
  return World_BlockStateSetEnergyEx(world, x, y, z, storage, amount, capacity,
                                     0, 0);
}

U128 World_BlockStateAddEnergyInternal(World *world, int x, int y, int z,
                                       int storage, U128 amount) {
  if (amount == 0 || storage < 0 || !WorldYInRange(y))
    return 0;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  U128 moved = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st && storage < st->energyCount) {
      BlockEnergyStorage *e = &st->energy[storage];
      U128 space = e->capacity > e->amount ? e->capacity - e->amount : 0;
      moved = amount < space ? amount : space;
      if (e->maxReceive > 0 && moved > e->maxReceive)
        moved = e->maxReceive;
      e->amount += moved;
      if (moved > 0)
        st->version++;
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

U128 World_BlockStateRemoveEnergyInternal(World *world, int x, int y, int z,
                                          int storage, U128 amount) {
  if (amount == 0 || storage < 0 || !WorldYInRange(y))
    return 0;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  U128 moved = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(
        LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st && storage < st->energyCount) {
      BlockEnergyStorage *e = &st->energy[storage];
      moved = amount < e->amount ? amount : e->amount;
      if (e->maxExtract > 0 && moved > e->maxExtract)
        moved = e->maxExtract;
      e->amount -= moved;
      if (moved > 0)
        st->version++;
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

static U128 TransferEnergyImpl(World *world, int sx, int sy, int sz,
                               int sStorage, int dx, int dy, int dz,
                               int dStorage, U128 amount, uint32_t srcBurst,
                               uint32_t dstBurst) {
  if (amount == 0 || sStorage < 0 || dStorage < 0 || !WorldYInRange(sy) ||
      !WorldYInRange(dy))
    return 0;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *sc = ChunkMap_Find(world, ChunkCoord(sx), ChunkCoord(sz));
  Chunk *dc = ChunkMap_Find(world, ChunkCoord(dx), ChunkCoord(dz));
  U128 moved = 0;
  if (sc && dc && sc->state != CHUNK_QUEUED && dc->state != CHUNK_QUEUED &&
      sc->states && dc->states) {
    BlockState *ss = sc->states[BlockStateIndex(
        LocalCoord(sx), sy - WORLD_HEIGHT_BASE, LocalCoord(sz))];
    size_t didx =
        BlockStateIndex(LocalCoord(dx), dy - WORLD_HEIGHT_BASE, LocalCoord(dz));
    if (dc->states[didx] == NULL)
      dc->states[didx] = calloc(1, sizeof(BlockState));
    BlockState *ds = dc->states[didx];
    if (ss && ds && sStorage < ss->energyCount) {
      BlockStateEnsureEnergy(ds, dStorage + 1);
      BlockEnergyStorage *src = &ss->energy[sStorage];
      BlockEnergyStorage *dst = &ds->energy[dStorage];
      U128 srcAvail = src->amount;
      U128 srcLimit =
          U128_Mul(src->maxExtract, U128_FromU64(srcBurst > 0 ? srcBurst : 1));
      if (srcLimit > 0 && srcAvail > srcLimit)
        srcAvail = srcLimit;
      U128 space =
          dst->capacity > dst->amount ? dst->capacity - dst->amount : 0;
      U128 dstLimit =
          U128_Mul(dst->maxReceive, U128_FromU64(dstBurst > 0 ? dstBurst : 1));
      if (dstLimit > 0 && space > dstLimit)
        space = dstLimit;
      moved = amount < srcAvail ? amount : srcAvail;
      if (moved > space)
        moved = space;
      if (moved > 0) {
        src->amount -= moved;
        dst->amount += moved;
        ss->version++;
        ds->version++;
      }
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

static bool World_EnergyCanReceive(World *world, int x, int y, int z,
                                   int storage) {
  BlockId bid = (BlockId)World_GetBlock(world, x, y, z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = Block_GetMachineDef(bid);
  if (m != NULL)
    return storage >= 0 && storage < m->energyStorageCount &&
           m->energyStorages[storage].input;
  if (bt == NULL)
    return false;
  for (int i = 0; i < bt->energyPortCount; i++)
    if (bt->energyPorts[i].storage == storage)
      return bt->energyPorts[i].canReceive;
  return false;
}

static bool World_EnergyCanExtract(World *world, int x, int y, int z,
                                   int storage) {
  BlockId bid = (BlockId)World_GetBlock(world, x, y, z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = Block_GetMachineDef(bid);
  if (m != NULL)
    return storage >= 0 && storage < m->energyStorageCount &&
           m->energyStorages[storage].output;
  if (bt == NULL)
    return false;
  for (int i = 0; i < bt->energyPortCount; i++)
    if (bt->energyPorts[i].storage == storage)
      return bt->energyPorts[i].canExtract;
  return false;
}

U128 World_BlockStateAddEnergy(World *world, int x, int y, int z, int storage,
                               U128 amount) {
  if (!World_EnergyCanReceive(world, x, y, z, storage))
    return 0;
  return World_BlockStateAddEnergyInternal(world, x, y, z, storage, amount);
}

U128 World_BlockStateRemoveEnergy(World *world, int x, int y, int z,
                                  int storage, U128 amount) {
  if (!World_EnergyCanExtract(world, x, y, z, storage))
    return 0;
  return World_BlockStateRemoveEnergyInternal(world, x, y, z, storage, amount);
}

U128 World_BlockStateTransferEnergyInternal(World *world, int sx, int sy,
                                            int sz, int sStorage, int dx,
                                            int dy, int dz, int dStorage,
                                            U128 amount) {
  return TransferEnergyImpl(world, sx, sy, sz, sStorage, dx, dy, dz, dStorage,
                            amount, 1, 1);
}

U128 World_BlockStateTransferEnergyBurst(World *world, int sx, int sy, int sz,
                                         int sStorage, int dx, int dy, int dz,
                                         int dStorage, U128 amount,
                                         uint32_t srcBurst, uint32_t dstBurst) {
  return TransferEnergyImpl(world, sx, sy, sz, sStorage, dx, dy, dz, dStorage,
                            amount, srcBurst, dstBurst);
}

U128 World_BlockStateTransferEnergy(World *world, int sx, int sy, int sz,
                                    int sStorage, int dx, int dy, int dz,
                                    int dStorage, U128 amount) {
  if (!World_EnergyCanExtract(world, sx, sy, sz, sStorage))
    return 0;
  if (!World_EnergyCanReceive(world, dx, dy, dz, dStorage))
    return 0;
  return World_BlockStateTransferEnergyInternal(world, sx, sy, sz, sStorage, dx,
                                                dy, dz, dStorage, amount);
}

U128 World_BlockStateTransferFluid(World *world, int sx, int sy, int sz,
                                   int sTank, int dx, int dy, int dz, int dTank,
                                   U128 amount) {
  if (amount == 0 || sTank < 0 || dTank < 0 || !WorldYInRange(sy) ||
      !WorldYInRange(dy))
    return 0;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *sc = ChunkMap_Find(world, ChunkCoord(sx), ChunkCoord(sz));
  Chunk *dc = ChunkMap_Find(world, ChunkCoord(dx), ChunkCoord(dz));
  U128 moved = 0;
  if (sc != NULL && dc != NULL && sc->state != CHUNK_QUEUED &&
      dc->state != CHUNK_QUEUED && sc->states != NULL && dc->states != NULL) {
    BlockState *ss = sc->states[BlockStateIndex(
        LocalCoord(sx), sy - WORLD_HEIGHT_BASE, LocalCoord(sz))];
    size_t didx =
        BlockStateIndex(LocalCoord(dx), dy - WORLD_HEIGHT_BASE, LocalCoord(dz));
    if (dc->states[didx] == NULL)
      dc->states[didx] = calloc(1, sizeof(BlockState));
    BlockState *ds = dc->states[didx];
    if (ss != NULL && ds != NULL && sTank < ss->fluidCount) {
      BlockStateEnsureFluids(ds, dTank + 1);
      BlockFluidTank *src = &ss->fluids[sTank];
      BlockFluidTank *dst = &ds->fluids[dTank];
      if (src->amount > 0 && dst->capacity > 0 &&
          (dst->id == FLUID_NONE || dst->amount == 0 || dst->id == src->id)) {
        U128 space =
            dst->capacity > dst->amount ? dst->capacity - dst->amount : 0;
        moved = amount < src->amount ? amount : src->amount;
        if (moved > space)
          moved = space;
        if (moved > 0) {
          dst->id = src->id;
          dst->amount += moved;
          src->amount -= moved;
          if (src->amount == 0)
            src->id = FLUID_NONE;
          ss->version++;
          ds->version++;
        }
      }
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

bool World_BlockStateEdit(World *world, int x, int y, int z,
                          void (*fn)(BlockState *st, void *ud), void *ud) {
  if (fn == NULL || !WorldYInRange(y))
    return false;
  WORLD_LOCK(world);
  world->stateChanges++;
  bool edited = false;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state != CHUNK_QUEUED && ChunkStatesEnsure(c) != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    fn(c->states[idx], ud);
    c->states[idx]->version++;
    edited = true;
  }
  WORLD_UNLOCK(world);
  return edited;
}

ItemStack *BlockState_AddSlot(BlockState *state, ItemId id, U128 count) {
  if (state == NULL)
    return NULL;
  if (state->slotCount == state->slotCap) {
    int nc = state->slotCap == 0 ? 4 : state->slotCap * 2;
    ItemStack *ns = realloc(state->slots, (size_t)nc * sizeof(ItemStack));
    if (ns == NULL)
      return NULL;
    state->slots = ns;
    state->slotCap = nc;
  }
  ItemStack *slot = &state->slots[state->slotCount++];
  slot->id = id;
  slot->count = count;
  state->version++;
  return slot;
}

bool BlockState_EnsureSlots(BlockState *state, int count) {
  if (state == NULL || count < 0)
    return false;
  while (state->slotCount < count) {
    if (BlockState_AddSlot(state, 0, 0) == NULL)
      return false;
  }
  return true;
}

ItemStack *BlockState_Slot(BlockState *state, int index) {
  if (state == NULL || index < 0 || index >= state->slotCount)
    return NULL;
  return &state->slots[index];
}

int BlockState_SlotCount(const BlockState *state) {
  return state != NULL ? state->slotCount : 0;
}

int BlockState_GetProgress(const BlockState *state) {
  return state != NULL ? state->progress : 0;
}

bool BlockState_SetProgress(BlockState *state, int progress) {
  if (state == NULL)
    return false;
  state->progress = progress;
  return true;
}

BlockKV *BlockState_KVFind(BlockState *state, const char *key) {
  if (state == NULL || key == NULL)
    return NULL;
  for (int i = 0; i < state->kvCount; i++)
    if (strncmp(state->kv[i].key, key, BLOCK_KV_KEY_MAX) == 0)
      return &state->kv[i];
  return NULL;
}

static BlockKV *KVSlot(BlockState *state, const char *key) {
  BlockKV *e = BlockState_KVFind(state, key);
  if (e != NULL)
    return e;
  if (state == NULL || key == NULL)
    return NULL;
  if (state->kvCount >= state->kvCap) {
    int nc = state->kvCap == 0 ? 8 : state->kvCap * 2;
    BlockKV *grown = realloc(state->kv, (size_t)nc * sizeof(BlockKV));
    if (grown == NULL)
      return NULL;
    state->kv = grown;
    state->kvCap = nc;
  }
  e = &state->kv[state->kvCount++];
  memset(e, 0, sizeof(*e));
  strncpy(e->key, key, BLOCK_KV_KEY_MAX - 1);
  return e;
}

int32_t BlockState_GetInt(BlockState *state, const char *key,
                          int32_t fallback) {
  BlockKV *e = BlockState_KVFind(state, key);
  return (e != NULL && e->type == BLOCK_KV_INT) ? e->i : fallback;
}

float BlockState_GetFloat(BlockState *state, const char *key, float fallback) {
  BlockKV *e = BlockState_KVFind(state, key);
  return (e != NULL && e->type == BLOCK_KV_FLOAT) ? e->f : fallback;
}

int BlockState_GetBool(BlockState *state, const char *key, int fallback) {
  BlockKV *e = BlockState_KVFind(state, key);
  return (e != NULL && e->type == BLOCK_KV_BOOL) ? e->b : fallback;
}

const char *BlockState_GetString(BlockState *state, const char *key,
                                 const char *fallback) {
  BlockKV *e = BlockState_KVFind(state, key);
  return (e != NULL && e->type == BLOCK_KV_STRING) ? e->s : fallback;
}

ItemId BlockState_GetItem(BlockState *state, const char *key, ItemId fallback) {
  BlockKV *e = BlockState_KVFind(state, key);
  if (e == NULL)
    return fallback;
  if (e->type == BLOCK_KV_ITEM || e->type == BLOCK_KV_INT)
    return (ItemId)e->i;
  return fallback;
}

FluidId BlockState_GetFluid(BlockState *state, const char *key,
                            FluidId fallback) {
  BlockKV *e = BlockState_KVFind(state, key);
  if (e == NULL)
    return fallback;
  if (e->type == BLOCK_KV_FLUID || e->type == BLOCK_KV_INT)
    return (FluidId)e->i;
  return fallback;
}

bool BlockState_SetInt(BlockState *state, const char *key, int32_t value) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_INT;
  e->i = value;
  state->version++;
  return true;
}

bool BlockState_SetFloat(BlockState *state, const char *key, float value) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_FLOAT;
  e->f = value;
  state->version++;
  return true;
}

bool BlockState_SetBool(BlockState *state, const char *key, int value) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_BOOL;
  e->b = value ? 1 : 0;
  state->version++;
  return true;
}

bool BlockState_SetString(BlockState *state, const char *key,
                          const char *value) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_STRING;
  memset(e->s, 0, sizeof(e->s));
  if (value != NULL)
    strncpy(e->s, value, sizeof(e->s) - 1);
  state->version++;
  return true;
}

bool BlockState_SetItem(BlockState *state, const char *key, ItemId id) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_ITEM;
  e->i = id;
  memset(e->s, 0, sizeof(e->s));
  if (id != ITEM_NONE) {
    Item *it = Item_Get(id);
    if (it != NULL && it->name != NULL)
      strncpy(e->s, it->name, sizeof(e->s) - 1);
  }
  state->version++;
  return true;
}

bool BlockState_SetFluid(BlockState *state, const char *key, FluidId id) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_FLUID;
  e->i = id;
  memset(e->s, 0, sizeof(e->s));
  if (id != FLUID_NONE) {
    Fluid *fl = Fluid_Get(id);
    if (fl != NULL && fl->name != NULL)
      strncpy(e->s, fl->name, sizeof(e->s) - 1);
  }
  state->version++;
  return true;
}

bool BlockState_Clear(BlockState *state, const char *key) {
  BlockKV *e = BlockState_KVFind(state, key);
  if (e == NULL)
    return false;
  int idx = (int)(e - state->kv);
  if (idx >= 0 && idx + 1 < state->kvCount)
    memmove(e, e + 1, (size_t)(state->kvCount - idx - 1) * sizeof(BlockKV));
  state->kvCount--;
  state->version++;
  return true;
}

void World_SpawnDrop(World *world, Vector3 pos, ItemId id, int count) {
  if (world == NULL || id == ITEM_NONE || count <= 0)
    return;
  if (world->dropFn != NULL) {
    world->dropFn(world, pos, id, count, world->dropCtx);
    return;
  }
}

int World_GetTint(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return 255;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  int out = 255;
  if (c != NULL && c->state != CHUNK_QUEUED && c->tint != NULL)
    out = c->tint[((LocalCoord(x) * WORLD_HEIGHT) + (y - WORLD_HEIGHT_BASE)) *
                      CHUNK_SIZE +
                  LocalCoord(z)];
  WORLD_UNLOCK(world);
  return out;
}

void World_TrackBlock(World *world, int x, int y, int z) {
  if (world == NULL)
    return;
  WORLD_LOCK(world);
  world->trackX = x;
  world->trackY = y;
  world->trackZ = z;
  world->trackActive = true;
  WORLD_UNLOCK(world);
}

void World_UntrackBlock(World *world) {
  if (world == NULL)
    return;
  WORLD_LOCK(world);
  world->trackActive = false;
  WORLD_UNLOCK(world);
}

void World_Remesh(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state != CHUNK_QUEUED) {
    c->blockVersion++;
    QueueMesh(world, c);
  }
  WORLD_UNLOCK(world);
}

void World_MarkDirty(World *world, int x, int y, int z) {
  World_Remesh(world, x, y, z);
}

uint16_t World_GetAux(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return 0;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  uint16_t out = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->aux != NULL)
    out = c->aux[((LocalCoord(x) * WORLD_HEIGHT) + (y - WORLD_HEIGHT_BASE)) *
                     CHUNK_SIZE +
                 LocalCoord(z)];
  WORLD_UNLOCK(world);
  return out;
}

void World_SetAux(World *world, int x, int y, int z, uint16_t aux) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return;
  WORLD_LOCK(world);
  world->stateChanges++;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state != CHUNK_QUEUED) {
    if (c->aux == NULL)
      c->aux = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE,
                      sizeof(uint16_t));
    if (c->aux != NULL)
      c->aux[((LocalCoord(x) * WORLD_HEIGHT) + (y - WORLD_HEIGHT_BASE)) *
                 CHUNK_SIZE +
             LocalCoord(z)] = aux;
  }
  WORLD_UNLOCK(world);
}

void World_SetTint(World *world, int x, int y, int z, uint8_t tint) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state != CHUNK_QUEUED) {
    if (c->tint == NULL) {
      c->tint = malloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE);
      if (c->tint != NULL)
        memset(c->tint, 255, (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE);
    }
    if (c->tint != NULL) {
      c->tint[((LocalCoord(x) * WORLD_HEIGHT) + (y - WORLD_HEIGHT_BASE)) *
                  CHUNK_SIZE +
              LocalCoord(z)] = tint;
      c->blockVersion++;
      QueueMesh(world, c);
    }
  }
  WORLD_UNLOCK(world);
}

static void EnsureRuntimeStateForBlockState(BlockState **slotRef, BlockId id) {
  if (!slotRef || id == BLOCK_AIR)
    return;
  BlockType *bt = Block_GetType(id);
  const MachineDef *m = Block_GetMachineDef(id);
  int ftc = m ? m->fluidTankCount : (bt ? bt->fluidPortCount : 0);
  int etc = m ? m->energyStorageCount : (bt ? bt->energyPortCount : 0);
  int sc = m ? m->slotCount : 0;
  if (ftc <= 0 && etc <= 0 && sc <= 0)
    return;
  if (*slotRef == NULL) {
    *slotRef = (BlockState *)calloc(1, sizeof(BlockState));
    if (*slotRef == NULL)
      return;
  }
  BlockState *st = *slotRef;
  if (ftc > 0) {
    BlockStateEnsureFluids(st, ftc);
    for (int t = 0; t < ftc; t++) {
      uint32_t cap =
          m && t < m->fluidTankCount
              ? m->fluidTanks[t].capacity
              : (t < bt->fluidPortCount ? bt->fluidPorts[t].capacity : 0);
      if (cap > 0 && st->fluids[t].capacity == 0)
        st->fluids[t].capacity = cap;
    }
  }
  if (etc > 0) {
    BlockStateEnsureEnergy(st, etc);
    for (int e = 0; e < etc; e++) {
      uint64_t cap = 0, mr = 0, me = 0;
      if (m && e < m->energyStorageCount) {
        uint64_t v = VoltageTier_EuPerTick((VoltageTier)m->voltageTier);
        if (m->energyStorages[e].hasTier)
          v = VoltageTier_EuPerTick(m->energyStorages[e].tier);
        cap = m->energyStorages[e].capacity;
        mr = m->energyStorages[e].maxReceive;
        me = m->energyStorages[e].maxExtract;
        if (cap == 0)
          cap = v * 32ull;
        if (mr == 0)
          mr = v * 2ull;
        if (me == 0)
          me = v;
      } else if (e < bt->energyPortCount) {
        cap = bt->energyPorts[e].capacity;
        mr = bt->energyPorts[e].maxReceive;
        me = bt->energyPorts[e].maxExtract;
      }
      if (cap > 0 && st->energy[e].capacity == 0) {
        st->energy[e].capacity = cap;
        st->energy[e].maxReceive = mr;
        st->energy[e].maxExtract = me;
      }
    }
  }
  if (sc > 0 && st->slotCount < sc) {
    ItemStack *nslots =
        (ItemStack *)realloc(st->slots, (size_t)sc * sizeof(ItemStack));
    if (nslots) {
      for (int i = st->slotCount; i < sc; i++)
        nslots[i] = (ItemStack){ITEM_NONE, 0, {0, 0}};
      st->slots = nslots;
      st->slotCount = sc;
      st->slotCap = sc;
    }
  }
}

void World_EnsureBlockRuntimeState(World *world, int x, int y, int z,
                                   BlockId id) {
  if (!world || id == BLOCK_AIR)
    return;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state == CHUNK_LOADED) {
    int lx = LocalCoord(x), ly = y - WORLD_HEIGHT_BASE, lz = LocalCoord(z);
    if (ly >= 0 && ly < WORLD_HEIGHT) {
      size_t idx = BlockStateIndex(lx, ly, lz);
      if (c->states == NULL)
        c->states = (BlockState **)calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT *
                                              CHUNK_SIZE,
                                          sizeof(BlockState *));
      if (c->states != NULL)
        EnsureRuntimeStateForBlockState(&c->states[idx], id);
    }
  }
  WORLD_UNLOCK(world);
}

static DetachedChunk *DetachedChunk_Find(World *world, int cx, int cz) {
  for (int i = 0; i < world->detachedChunkCount; i++)
    if (world->detachedChunks[i].cx == cx && world->detachedChunks[i].cz == cz)
      return &world->detachedChunks[i];
  return NULL;
}

static DetachedChunk *DetachedChunk_GetOrCreate(World *world, int cx, int cz) {
  DetachedChunk *dc = DetachedChunk_Find(world, cx, cz);
  if (dc != NULL)
    return dc;
  if (world->detachedChunkCount == world->detachedChunkCap) {
    int nc = world->detachedChunkCap == 0 ? 8 : world->detachedChunkCap * 2;
    DetachedChunk *nd =
        realloc(world->detachedChunks, (size_t)nc * sizeof(DetachedChunk));
    if (nd == NULL)
      return NULL;
    world->detachedChunks = nd;
    world->detachedChunkCap = nc;
  }
  dc = &world->detachedChunks[world->detachedChunkCount++];
  dc->cx = cx;
  dc->cz = cz;
  dc->entries = NULL;
  dc->count = 0;
  dc->cap = 0;
  return dc;
}

BlockState *World_FindDetachedStateLocked(World *world, int x, int y, int z,
                                          BlockId *outId) {
  if (world == NULL || y < WORLD_HEIGHT_BASE ||
      y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return NULL;
  DetachedChunk *dc = DetachedChunk_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (dc == NULL)
    return NULL;
  int32_t idx = (int32_t)BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE,
                                         LocalCoord(z));
  for (int e = 0; e < dc->count; e++) {
    if (dc->entries[e].index == idx) {
      if (outId != NULL)
        *outId = dc->entries[e].id;
      return dc->entries[e].state;
    }
  }
  return NULL;
}

bool World_DetachedStateExistsLocked(World *world, int x, int y, int z,
                                     BlockId id) {
  BlockId did = BLOCK_AIR;
  BlockState *st = World_FindDetachedStateLocked(world, x, y, z, &did);
  return st != NULL && did == id;
}

void World_DetachChunkStatesLocked(World *world, Chunk *chunk) {
  if (world == NULL || chunk == NULL || chunk->states == NULL)
    return;
  size_t per = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  DetachedChunk *dc = NULL;
  for (size_t k = 0; k < per; k++) {
    BlockState *st = chunk->states[k];
    if (st == NULL)
      continue;
    if (dc == NULL) {
      dc = DetachedChunk_GetOrCreate(world, chunk->chunkX, chunk->chunkZ);
      if (dc == NULL)
        return;
    }
    if (dc->count == dc->cap) {
      int nc = dc->cap == 0 ? 8 : dc->cap * 2;
      DetachedBlockState *ne =
          realloc(dc->entries, (size_t)nc * sizeof(DetachedBlockState));
      if (ne == NULL)
        return;
      dc->entries = ne;
      dc->cap = nc;
    }
    int lx = (int)(k / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
    int ly = (int)((k / CHUNK_SIZE) % WORLD_HEIGHT);
    int lz = (int)(k % CHUNK_SIZE);
    dc->entries[dc->count].index = (int32_t)k;
    dc->entries[dc->count].id = chunk->blocks[lx][ly][lz];
    dc->entries[dc->count].state = st;
    dc->count++;
    chunk->states[k] = NULL;
  }
}

void World_ReattachChunkStatesLocked(World *world, Chunk *chunk) {
  if (world == NULL || chunk == NULL || world->detachedChunkCount == 0)
    return;
  for (int i = 0; i < world->detachedChunkCount; i++) {
    DetachedChunk *dc = &world->detachedChunks[i];
    if (dc->cx != chunk->chunkX || dc->cz != chunk->chunkZ)
      continue;
    if (chunk->state == CHUNK_QUEUED)
      return;
    size_t per = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
    if (chunk->states == NULL)
      chunk->states = calloc(per, sizeof(BlockState *));
    if (chunk->states == NULL)
      return;
    for (int e = 0; e < dc->count; e++)
      chunk->states[dc->entries[e].index] = dc->entries[e].state;
    free(dc->entries);
    world->detachedChunks[i] =
        world->detachedChunks[--world->detachedChunkCount];
    return;
  }
}

void World_DetachedStatesFreeLocked(World *world) {
  if (world == NULL)
    return;
  for (int i = 0; i < world->detachedChunkCount; i++) {
    DetachedChunk *dc = &world->detachedChunks[i];
    for (int e = 0; e < dc->count; e++)
      BlockStateFree(dc->entries[e].state);
    free(dc->entries);
  }
  free(world->detachedChunks);
  world->detachedChunks = NULL;
  world->detachedChunkCount = 0;
  world->detachedChunkCap = 0;
}

void World_EnsureChunkRuntimeStateLocked(Chunk *c) {
  if (c == NULL)
    return;
  size_t per = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int lx = 0; lx < CHUNK_SIZE; lx++) {
    for (int ly = 0; ly < WORLD_HEIGHT; ly++) {
      for (int lz = 0; lz < CHUNK_SIZE; lz++) {
        BlockId id = c->blocks[lx][ly][lz];
        if (id == BLOCK_AIR)
          continue;
        BlockType *bt = Block_GetType(id);
        const MachineDef *m = Block_GetMachineDef(id);
        int ftc = m ? m->fluidTankCount : (bt ? bt->fluidPortCount : 0);
        int etc = m ? m->energyStorageCount : (bt ? bt->energyPortCount : 0);
        int sc = m ? m->slotCount : 0;
        if (ftc <= 0 && etc <= 0 && sc <= 0)
          continue;
        if (c->states == NULL)
          c->states = (BlockState **)calloc(per, sizeof(BlockState *));
        if (c->states == NULL)
          return;
        size_t idx = BlockStateIndex(lx, ly, lz);
        EnsureRuntimeStateForBlockState(&c->states[idx], id);
      }
    }
  }
}
