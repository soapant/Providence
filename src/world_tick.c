#include "world_internal.h"

static bool BlockIsTickable(BlockId id) {
  BlockType *b = Block_GetType(id);
  return b->tick != NULL || b->tickDef != NULL || b->randomTick != NULL;
}

static uint32_t TickKey(int lx, int iy, int lz) {
  return (uint32_t)(lx | (lz << 4) | (iy << 8));
}

static int ChunkTickableFind(const Chunk *c, uint32_t key) {
  for (int i = 0; i < c->tickableCount; i++)
    if (c->tickables[i] == key)
      return i;
  return -1;
}

static void ChunkTickableAppend(Chunk *c, uint32_t key) {
  if (c->tickableCount == c->tickableCap) {
    int nc = c->tickableCap == 0 ? 16 : c->tickableCap * 2;
    uint32_t *nt = realloc(c->tickables, (size_t)nc * sizeof(uint32_t));
    if (nt == NULL)
      return;
    c->tickables = nt;
    c->tickableCap = nc;
  }
  c->tickables[c->tickableCount++] = key;
}

static void ChunkTickableAdd(Chunk *c, uint32_t key) {
  if (ChunkTickableFind(c, key) >= 0)
    return;
  ChunkTickableAppend(c, key);
}

static void ChunkTickableRemove(Chunk *c, uint32_t key) {
  int i = ChunkTickableFind(c, key);
  if (i < 0)
    return;
  c->tickables[i] = c->tickables[--c->tickableCount];
}

void ChunkTickableRebuild(Chunk *c) {
  c->tickableCount = 0;
  for (int x = 0; x < CHUNK_SIZE; x++)
    for (int iy = 0; iy < WORLD_HEIGHT; iy++)
      for (int z = 0; z < CHUNK_SIZE; z++)
        if (BlockIsTickable(c->blocks[x][iy][z]))
          ChunkTickableAppend(c, TickKey(x, iy, z));
}

void ChunkTickableUpdate(Chunk *c, int lx, int iy, int lz, BlockId oldId,
                         BlockId newId) {
  bool was = BlockIsTickable(oldId), now = BlockIsTickable(newId);
  uint32_t key = TickKey(lx, iy, lz);
  if (was && !now)
    ChunkTickableRemove(c, key);
  else if (!was && now)
    ChunkTickableAdd(c, key);
}

static bool TickLess(const ScheduledTick *a, const ScheduledTick *b) {
  if (a->time != b->time)
    return a->time < b->time;
  if (a->priority != b->priority)
    return a->priority < b->priority;
  return a->order < b->order;
}

static void TickSiftUp(World *world, int i) {
  ScheduledTick *h = world->ticks;
  while (i > 0) {
    int parent = (i - 1) / 2;
    if (!TickLess(&h[i], &h[parent]))
      break;
    ScheduledTick tmp = h[i];
    h[i] = h[parent];
    h[parent] = tmp;
    i = parent;
  }
}

static void TickSiftDown(World *world, int i) {
  ScheduledTick *h = world->ticks;
  int n = world->tickCount;
  for (;;) {
    int l = 2 * i + 1, r = 2 * i + 2, m = i;
    if (l < n && TickLess(&h[l], &h[m]))
      m = l;
    if (r < n && TickLess(&h[r], &h[m]))
      m = r;
    if (m == i)
      break;
    ScheduledTick tmp = h[i];
    h[i] = h[m];
    h[m] = tmp;
    i = m;
  }
}

static uint64_t TickKeyPos(int x, int y, int z, uint16_t type) {
  uint64_t h = (uint64_t)(uint32_t)x * 0x9E3779B185EBCA6DULL;
  h ^= (uint64_t)(uint32_t)y * 0xC2B2AE3D27D4EB4FULL;
  h ^= (uint64_t)(uint32_t)z * 0x165667B19E3779F9ULL;
  h ^= (uint64_t)type * 0x27D4EB2F165667C5ULL;
  if (h == 0)
    h = 1;
  return h;
}

static bool TickSetHas(const World *world, uint64_t key) {
  if (world->tickSetCap == 0)
    return false;
  uint32_t mask = (uint32_t)world->tickSetCap - 1;
  uint32_t idx = (uint32_t)key & mask;
  for (uint32_t n = 0; n < (uint32_t)world->tickSetCap;
       n++, idx = (idx + 1) & mask) {
    if (world->tickSetOcc[idx] == 0)
      return false;
    if (world->tickSetOcc[idx] == 1 && world->tickSet[idx] == key)
      return true;
  }
  return false;
}

static bool TickSetAdd(World *world, uint64_t key) {
  if (world->tickSetCap == 0)
    return false;
  uint32_t mask = (uint32_t)world->tickSetCap - 1;
  uint32_t idx = (uint32_t)key & mask;
  int tomb = -1;
  for (uint32_t n = 0; n < (uint32_t)world->tickSetCap;
       n++, idx = (idx + 1) & mask) {
    uint8_t occ = world->tickSetOcc[idx];
    if (occ == 1) {
      if (world->tickSet[idx] == key)
        return true;
    } else if (occ == 2) {
      if (tomb < 0)
        tomb = (int)idx;
    } else {
      if (tomb >= 0)
        idx = (uint32_t)tomb;
      world->tickSet[idx] = key;
      world->tickSetOcc[idx] = 1;
      return true;
    }
  }
  if (tomb >= 0) {
    world->tickSet[tomb] = key;
    world->tickSetOcc[tomb] = 1;
    return true;
  }
  return false;
}

static void TickSetRemove(World *world, uint64_t key) {
  if (world->tickSetCap == 0)
    return;
  uint32_t mask = (uint32_t)world->tickSetCap - 1;
  uint32_t idx = (uint32_t)key & mask;
  for (uint32_t n = 0; n < (uint32_t)world->tickSetCap;
       n++, idx = (idx + 1) & mask) {
    uint8_t occ = world->tickSetOcc[idx];
    if (occ == 0)
      return;
    if (occ == 1 && world->tickSet[idx] == key) {
      world->tickSetOcc[idx] = 2;
      return;
    }
  }
}

static void TickSetRebuild(World *world) {
  int need = 1;
  while (need < (world->tickCount + 1) * 2)
    need <<= 1;
  if (need < 64)
    need = 64;
  uint64_t *keys = calloc((size_t)need, sizeof(uint64_t));
  uint8_t *occ = calloc((size_t)need, sizeof(uint8_t));
  if (keys == NULL || occ == NULL) {
    free(keys);
    free(occ);
    return;
  }
  free(world->tickSet);
  free(world->tickSetOcc);
  world->tickSet = keys;
  world->tickSetOcc = occ;
  world->tickSetCap = need;
  for (int i = 0; i < world->tickCount; i++) {
    ScheduledTick *t = &world->ticks[i];
    TickSetAdd(world, TickKeyPos(t->x, t->y, t->z, t->type));
  }
}

static bool TickSetEnsure(World *world, int extra) {
  int needCount = world->tickCount + extra + 1;
  if (world->tickSetCap > needCount * 2)
    return true;
  TickSetRebuild(world);
  return world->tickSetCap > needCount;
}

static ScheduledTick TickPopMinLocked(World *world) {
  ScheduledTick *h = world->ticks;
  ScheduledTick top = h[0];
  world->tickCount--;
  if (world->tickCount > 0) {
    h[0] = h[world->tickCount];
    TickSiftDown(world, 0);
  }
  TickSetRemove(world, TickKeyPos(top.x, top.y, top.z, top.type));
  return top;
}

void ScheduleTickLockedPrio(World *world, int x, int y, int z, BlockId type,
                            uint32_t delay, int priority) {
  if (!world->schedulingEnabled)
    return;
  BlockType *bt = (type < Block_Count()) ? Block_GetType(type) : NULL;
  if (bt == NULL || (bt->tick == NULL && bt->tickDef == NULL))
    return;
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return;
  uint64_t key = TickKeyPos(x, y, z, (uint16_t)type);
  if (TickSetHas(world, key))
    return;
  if (!TickSetEnsure(world, 1))
    return;
  if (delay < 1)
    delay = 1;
  if (priority > 127)
    priority = 127;
  if (priority < -128)
    priority = -128;

  if (world->tickCount == world->tickCap) {
    int newCap = world->tickCap == 0 ? 64 : world->tickCap * 2;
    ScheduledTick *nt =
        realloc(world->ticks, (size_t)newCap * sizeof(ScheduledTick));
    if (nt == NULL)
      return;
    world->ticks = nt;
    world->tickCap = newCap;
  }
  ScheduledTick *t = &world->ticks[world->tickCount];
  t->x = x;
  t->y = y;
  t->z = z;
  t->time = world->tickTime + delay;
  t->order = world->tickOrder++;
  t->type = (uint16_t)type;
  t->priority = (int8_t)priority;
  world->tickCount++;
  TickSiftUp(world, world->tickCount - 1);
  TickSetAdd(world, key);
}

void ScheduleTickLocked(World *world, int x, int y, int z, BlockId type,
                        uint32_t delay) {
  ScheduleTickLockedPrio(world, x, y, z, type, delay, 0);
}

static int ChunkKeyCmp(const void *a, const void *b) {
  int64_t ka = *(const int64_t *)a;
  int64_t kb = *(const int64_t *)b;
  return (ka > kb) - (ka < kb);
}

void TickRemoveChunksLocked(World *world, const Chunk *const *chunks,
                            int chunkCount) {
  if (world == NULL || chunks == NULL || chunkCount <= 0)
    return;
  int64_t *keys = malloc((size_t)chunkCount * sizeof(int64_t));
  if (keys == NULL)
    return;
  for (int i = 0; i < chunkCount; i++)
    keys[i] = ((int64_t)(uint32_t)chunks[i]->chunkX << 32) |
              (uint32_t)chunks[i]->chunkZ;
  qsort(keys, (size_t)chunkCount, sizeof(int64_t), ChunkKeyCmp);
  int w = 0;
  for (int i = 0; i < world->tickCount; i++) {
    ScheduledTick t = world->ticks[i];
    int64_t key =
        ((int64_t)(uint32_t)ChunkCoord(t.x) << 32) | (uint32_t)ChunkCoord(t.z);
    bool removed = bsearch(&key, keys, (size_t)chunkCount, sizeof(int64_t),
                           ChunkKeyCmp) != NULL;
    if (removed &&
        !World_DetachedStateExistsLocked(world, t.x, t.y, t.z, (BlockId)t.type))
      continue;
    world->ticks[w++] = t;
  }
  free(keys);
  world->tickCount = w;
  for (int i = world->tickCount / 2 - 1; i >= 0; i--)
    TickSiftDown(world, i);
  TickSetRebuild(world);
}

void TickRemoveChunkLocked(World *world, int cx, int cz) {
  Chunk tmp = {0};
  tmp.chunkX = cx;
  tmp.chunkZ = cz;
  const Chunk *p = &tmp;
  TickRemoveChunksLocked(world, &p, 1);
}

void SeedChunkTicksLocked(World *world, Chunk *chunk) {
  ChunkTickableRebuild(chunk);
  World_EnsureChunkRuntimeStateLocked(chunk);
  if (!world->schedulingEnabled)
    return;
  int baseX = chunk->chunkX * CHUNK_SIZE;
  int baseZ = chunk->chunkZ * CHUNK_SIZE;
  for (int x = 0; x < CHUNK_SIZE; x++) {
    for (int iy = 0; iy < WORLD_HEIGHT; iy++) {
      for (int z = 0; z < CHUNK_SIZE; z++) {
        BlockId id = chunk->blocks[x][iy][z];
        BlockType *bt = Block_GetType(id);
        if ((bt->tick != NULL || bt->tickDef != NULL) && bt->tickOnPlace) {
          uint32_t delay = bt->tickInterval > 0 ? bt->tickInterval : 1;
          ScheduleTickLockedPrio(world, baseX + x, iy + WORLD_HEIGHT_BASE,
                                 baseZ + z, id, delay, bt->tickPriority);
        }
      }
    }
  }
}

void World_ScheduleTick(World *world, int x, int y, int z,
                        uint32_t delayTicks) {
  WORLD_LOCK(world);
  BlockId type = BLOCK_AIR;
  int ly = y - WORLD_HEIGHT_BASE;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state != CHUNK_QUEUED && ly >= 0 && ly < WORLD_HEIGHT)
    type = c->blocks[LocalCoord(x)][ly][LocalCoord(z)];
  ScheduleTickLocked(world, x, y, z, type, delayTicks);
  WORLD_UNLOCK(world);
}

void World_ScheduleTickFor(World *world, int x, int y, int z, BlockId type,
                           uint32_t delayTicks) {
  WORLD_LOCK(world);
  BlockType *bt = type < Block_Count() ? Block_GetType(type) : NULL;
  ScheduleTickLockedPrio(world, x, y, z, type, delayTicks,
                         bt != NULL ? bt->tickPriority : 0);
  WORLD_UNLOCK(world);
}

void World_ScheduleTickPriority(World *world, int x, int y, int z, BlockId type,
                                uint32_t delayTicks, int priority) {
  WORLD_LOCK(world);
  ScheduleTickLockedPrio(world, x, y, z, type, delayTicks, priority);
  WORLD_UNLOCK(world);
}

static uint32_t XorShift32(uint32_t *s) {
  uint32_t x = *s;
  if (x == 0)
    x = 1u;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *s = x;
  return x;
}

static void RandomTickPass(World *world, uint64_t now) {
  WORLD_LOCK(world);
  int cap = world->capacity > 0 ? world->capacity : 1;
  if (world->randomSnapCap < cap) {
    Chunk **ns = realloc(world->randomSnap, sizeof(Chunk *) * (size_t)cap);
    if (ns != NULL) {
      world->randomSnap = ns;
      world->randomSnapCap = cap;
    }
  }
  Chunk **snap = world->randomSnap;
  if (snap == NULL) {
    WORLD_UNLOCK(world);
    return;
  }
  int cnt = 0;
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c != NULL && c->state == CHUNK_LOADED && c->tickableCount > 0)
      snap[cnt++] = c;
  }
  WORLD_UNLOCK(world);

  for (int i = 0; i < cnt; i++) {
    int cx = snap[i]->chunkX, cz = snap[i]->chunkZ;
    uint32_t rng = NoiseHash(world->seed, cx, cz, (int)(now & 0x7fffffff));
    for (int k = 0; k < RANDOM_TICK_SPEED; k++) {
      BlockRandomTickFn fn = NULL;
      BlockId id = BLOCK_AIR;
      int gx = 0, gy = 0, gz = 0;

      WORLD_LOCK(world);
      Chunk *c = ChunkMap_Find(world, cx, cz);
      if (c != NULL && c->state == CHUNK_LOADED && c->tickableCount > 0) {
        int idx = (int)(XorShift32(&rng) % (uint32_t)c->tickableCount);
        uint32_t key = c->tickables[idx];
        int lx = (int)(key & 15u), lz = (int)((key >> 4) & 15u),
            iy = (int)(key >> 8);
        id = c->blocks[lx][iy][lz];
        fn = Block_GetType(id)->randomTick;
        gx = cx * CHUNK_SIZE + lx;
        gz = cz * CHUNK_SIZE + lz;
        gy = iy + WORLD_HEIGHT_BASE;
      }
      WORLD_UNLOCK(world);

      if (fn != NULL)
        fn(world, gx, gy, gz, id, now);
    }
  }
}

#define ORE_REGROW_TICKS 0

void World_ScheduleOreRegrow(World *world, int x, int y, int z, BlockId block) {
  if (world == NULL || block == BLOCK_AIR)
    return;
  for (int i = 0; i < world->oreRegrowCount; i++) {
    OreRegrow *r = &world->oreRegrows[i];
    if (r->x == x && r->y == y && r->z == z)
      return;
  }
  if (world->oreRegrowCount >= world->oreRegrowCap) {
    int nc = world->oreRegrowCap == 0 ? 64 : world->oreRegrowCap * 2;
    OreRegrow *nr = realloc(world->oreRegrows, (size_t)nc * sizeof(OreRegrow));
    if (nr == NULL)
      return;
    world->oreRegrows = nr;
    world->oreRegrowCap = nc;
  }
  world->oreRegrows[world->oreRegrowCount++] =
      (OreRegrow){x, y, z, block, world->tickTime + ORE_REGROW_TICKS};
}

static void World_ProcessOreRegrows(World *world, uint64_t now) {
  for (int i = 0; i < world->oreRegrowCount;) {
    OreRegrow *r = &world->oreRegrows[i];
    if (r->due > now) {
      i++;
      continue;
    }
    if (World_GetBlock(world, r->x, r->y, r->z) == BLOCK_AIR)
      World_SetBlock(world, r->x, r->y, r->z, r->block);
    world->oreRegrows[i] = world->oreRegrows[--world->oreRegrowCount];
  }
}

#define TICK_SLICE_BUDGET_US 2000u

void World_Tick(World *world) {
  uint64_t now = world->tickTime;
  bool profile = world->profileTicks;
  uint64_t tickStartUs = profile ? Platform_NowMicros() : 0;
  uint64_t machineUs = 0;
  if (!world->tickDueActive) {
    World_ProcessOreRegrows(world, now);
    world->tickDueCount = 0;
    WORLD_LOCK(world);
    while (world->tickCount > 0 && world->ticks[0].time <= now &&
           world->tickDueCount < MAX_SCHEDULED_PER_TICK) {
      ScheduledTick t = TickPopMinLocked(world);
      if (world->tickDueCount == world->tickDueCap) {
        int nc = world->tickDueCap == 0 ? 64 : world->tickDueCap * 2;
        ScheduledTick *nd =
            realloc(world->tickDue, (size_t)nc * sizeof(ScheduledTick));
        if (nd == NULL)
          break;
        world->tickDue = nd;
        world->tickDueCap = nc;
      }
      world->tickDue[world->tickDueCount++] = t;
    }
    WORLD_UNLOCK(world);
    world->tickDuePos = 0;
    world->tickDueActive = true;
    if (profile)
      world->profileScheduledLast = (uint32_t)world->tickDueCount;
  }

  uint64_t sliceStartUs = Platform_NowMicros();
  while (world->tickDuePos < world->tickDueCount) {
    if (world->tickDuePos > 0 && (world->tickDuePos & 31) == 0 &&
        Platform_NowMicros() - sliceStartUs > TICK_SLICE_BUDGET_US)
      return;
    ScheduledTick t = world->tickDue[world->tickDuePos++];
    int cx = ChunkCoord(t.x), cz = ChunkCoord(t.z);
    int lx = LocalCoord(t.x), lz = LocalCoord(t.z);
    int ly = t.y - WORLD_HEIGHT_BASE;
    if (ly < 0 || ly >= WORLD_HEIGHT)
      continue;

    WORLD_LOCK(world);
    Chunk *c = ChunkMap_Find(world, cx, cz);
    bool ok =
        (c != NULL && c->state != CHUNK_QUEUED &&
         c->blocks[lx][ly][lz] == t.type) ||
        World_DetachedStateExistsLocked(world, t.x, t.y, t.z, (BlockId)t.type);
    BlockTickFn fn = NULL;
    BlockTickDefFn fnDef = NULL;
    void *fnDefData = NULL;
    uint16_t interval = 0;
    if (ok) {
      BlockType *bt = Block_GetType(t.type);
      fn = bt->tick;
      fnDef = bt->tickDef;
      fnDefData = bt->tickDefData;
      interval = bt->tickInterval;
    }
    WORLD_UNLOCK(world);
    uint64_t machineStartUs = profile ? Platform_NowMicros() : 0;
    if (fnDef != NULL)
      fnDef(world, t.x, t.y, t.z, (BlockId)t.type, now, fnDefData);
    else if (fn != NULL)
      fn(world, t.x, t.y, t.z, (BlockId)t.type, now);
    else
      continue;
    if (profile)
      machineUs += Platform_NowMicros() - machineStartUs;

    if (interval > 0) {
      WORLD_LOCK(world);
      Chunk *c2 = ChunkMap_Find(world, cx, cz);
      bool still = (c2 != NULL && c2->state != CHUNK_QUEUED &&
                    c2->blocks[lx][ly][lz] == t.type) ||
                   World_DetachedStateExistsLocked(world, t.x, t.y, t.z,
                                                   (BlockId)t.type);
      WORLD_UNLOCK(world);
      if (still)
        World_ScheduleTickFor(world, t.x, t.y, t.z, (BlockId)t.type, interval);
    }
  }

  uint32_t executed = (uint32_t)world->tickDuePos;
  world->tickDueCount = 0;
  world->tickDuePos = 0;
  world->tickDueActive = false;
  RandomTickPass(world, now);
  if (world->postTickFn != NULL)
    world->postTickFn(world, now, world->postTickCtx);
  world->tickTime = now + 1;
  world->playTicks++;
  if (profile) {
    uint64_t elapsedUs = Platform_NowMicros() - tickStartUs;
    world->profileTickUsLast = elapsedUs;
    world->profileMachineUsLast = machineUs;
    if (elapsedUs > world->profileTickUsMax)
      world->profileTickUsMax = elapsedUs;
    if (machineUs > world->profileMachineUsMax)
      world->profileMachineUsMax = machineUs;
    world->profileTickUsTotal += elapsedUs;
    world->profileMachineUsTotal += machineUs;
    world->profileTickCount++;
    world->profileExecutedLast = executed;
  }
}

void World_ResetTickProfile(World *world) {
  if (world == NULL)
    return;
  world->profileTickUsLast = 0;
  world->profileMachineUsLast = 0;
  world->profileTickUsMax = 0;
  world->profileMachineUsMax = 0;
  world->profileTickUsTotal = 0;
  world->profileMachineUsTotal = 0;
  world->profileTickCount = 0;
  world->profileScheduledLast = 0;
  world->profileExecutedLast = 0;
}

void World_SetPostTickHook(World *world, WorldPostTickFn fn, void *ctx) {
  if (world == NULL)
    return;
  world->postTickFn = fn;
  world->postTickCtx = ctx;
}

void World_AdvanceTicks(World *world, float dt) {
  if (dt < 0.0f)
    dt = 0.0f;
  if (dt > 0.25f)
    dt = 0.25f;
  world->tickAccum += dt;

  float hz = world->tickHz > 0.0f ? world->tickHz : (float)TICK_HZ;
  float tickDt = 1.0f / hz;
  int maxTicksPerFrame = (int)(hz / 20.0f);
  if (maxTicksPerFrame < 4)
    maxTicksPerFrame = 4;
  if (maxTicksPerFrame > 64)
    maxTicksPerFrame = 64;
  int n = 0;
  while ((world->tickAccum >= tickDt || world->tickDueActive) &&
         n < maxTicksPerFrame) {
    uint64_t before = world->tickTime;
    World_Tick(world);
    if (world->tickTime != before)
      world->tickAccum -= tickDt;
    n++;
  }
  float cap = tickDt * (float)maxTicksPerFrame;
  if (world->tickAccum > cap)
    world->tickAccum = cap;
}
