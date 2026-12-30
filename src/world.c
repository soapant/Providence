#include "world_internal.h"
#include "block_keys.h"
#include "machines.h"
#include "ore_gen.h"

int ChunkCoord(int v) {
  return v >= 0 ? v / CHUNK_SIZE : -((-v + CHUNK_SIZE - 1) / CHUNK_SIZE);
}

int LocalCoord(int v) {
  int c = ChunkCoord(v);
  return v - c * CHUNK_SIZE;
}

static int ChebyshevDistance(int ax, int az, int bx, int bz) {
  int dx = abs(ax - bx);
  int dz = abs(az - bz);
  return dx > dz ? dx : dz;
}

static uint32_t ChunkMap_Hash(int cx, int cz) {
  uint32_t h = (uint32_t)cx * 0x9E3779B1u ^ (uint32_t)cz * 0x85EBCA77u;
  h ^= h >> 16;
  h *= 0x7FEB352Du;
  h ^= h >> 15;
  return h;
}

Chunk *ChunkMap_Find(const World *world, int cx, int cz) {
  if (world->capacity == 0)
    return NULL;
  uint32_t mask = (uint32_t)world->capacity - 1;
  uint32_t idx = ChunkMap_Hash(cx, cz) & mask;
  for (;;) {
    Chunk *c = world->table[idx];
    if (c == NULL)
      return NULL;
    if (c->chunkX == cx && c->chunkZ == cz)
      return c;
    idx = (idx + 1) & mask;
  }
}

int ChunkMap_FindIndex(const World *world, int cx, int cz) {
  uint32_t mask = (uint32_t)world->capacity - 1;
  uint32_t idx = ChunkMap_Hash(cx, cz) & mask;
  for (;;) {
    Chunk *c = world->table[idx];
    if (c == NULL)
      return -1;
    if (c->chunkX == cx && c->chunkZ == cz)
      return (int)idx;
    idx = (idx + 1) & mask;
  }
}

void ChunkMap_Grow(World *world) {
  int oldCap = world->capacity;
  Chunk **old = world->table;
  int newCap = oldCap * 2;
  world->table = calloc((size_t)newCap, sizeof(Chunk *));
  world->capacity = newCap;
  uint32_t mask = (uint32_t)newCap - 1;
  for (int i = 0; i < oldCap; i++) {
    Chunk *c = old[i];
    if (c == NULL)
      continue;
    uint32_t idx = ChunkMap_Hash(c->chunkX, c->chunkZ) & mask;
    while (world->table[idx] != NULL)
      idx = (idx + 1) & mask;
    world->table[idx] = c;
  }
  free(old);
}

void ChunkMap_Insert(World *world, Chunk *chunk) {
  if (world->capacity == 0) {
    world->capacity = 64;
    world->table = calloc((size_t)world->capacity, sizeof(Chunk *));
  }
  if ((world->count + 1) * 10 >= world->capacity * 7) {
    ChunkMap_Grow(world);
  }
  uint32_t mask = (uint32_t)world->capacity - 1;
  uint32_t idx = ChunkMap_Hash(chunk->chunkX, chunk->chunkZ) & mask;
  while (world->table[idx] != NULL)
    idx = (idx + 1) & mask;
  world->table[idx] = chunk;
  world->count++;
}

void ChunkMap_RemoveAt(World *world, int idx) {
  int cap = world->capacity;
  int hole = idx;
  int i = idx;
  for (;;) {
    i = (i + 1) & (cap - 1);
    Chunk *c = world->table[i];
    if (c == NULL)
      break;
    int ideal =
        (int)(ChunkMap_Hash(c->chunkX, c->chunkZ) & (uint32_t)(cap - 1));
    bool belongs = (hole < i) ? (ideal > hole && ideal <= i)
                              : (ideal > hole || ideal <= i);
    if (!belongs) {
      world->table[hole] = c;
      hole = i;
    }
  }
  world->table[hole] = NULL;
  world->count--;
}

uint32_t NoiseHash(uint64_t seed, int x, int y, int z) {
  uint32_t h = (uint32_t)(x * 374761393u) ^ (uint32_t)(y * 668265263u) ^
               (uint32_t)(z * 1440662683u) ^
               (uint32_t)(seed * 0x9E3779B97F4A7C15ULL) ^
               (uint32_t)(seed >> 32);
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

static float Hash01(uint64_t seed, int x, int y, int z) {
  return (float)(NoiseHash(seed, x, y, z) & 0xFFFFFF) / 16777215.0f;
}

static float Smooth(float t) { return t * t * (3.0f - 2.0f * t); }

static float ValueNoise2(uint64_t seed, float x, float z) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  float fx = x - (float)ix, fz = z - (float)iz;
  float a = Hash01(seed, ix, 0, iz);
  float b = Hash01(seed, ix + 1, 0, iz);
  float c = Hash01(seed, ix, 0, iz + 1);
  float d = Hash01(seed, ix + 1, 0, iz + 1);
  float sx = Smooth(fx), sz = Smooth(fz);
  float v = a + (b - a) * sx;
  float w = c + (d - c) * sx;
  return v + (w - v) * sz;
}

static float ValueNoise3(uint64_t seed, float x, float y, float z) {
  int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
  float fx = x - (float)ix, fy = y - (float)iy, fz = z - (float)iz;
  float sx = Smooth(fx), sy = Smooth(fy), sz = Smooth(fz);

  float a = Hash01(seed, ix, iy, iz), b = Hash01(seed, ix + 1, iy, iz);
  float c = Hash01(seed, ix, iy, iz + 1), d = Hash01(seed, ix + 1, iy, iz + 1);
  float e = Hash01(seed, ix, iy + 1, iz), f = Hash01(seed, ix + 1, iy + 1, iz);
  float g = Hash01(seed, ix, iy + 1, iz + 1),
        h = Hash01(seed, ix + 1, iy + 1, iz + 1);

  float v00 = a + (b - a) * sx;
  float v01 = c + (d - c) * sx;
  float v10 = e + (f - e) * sx;
  float v11 = g + (h - g) * sx;

  float w0 = v00 + (v01 - v00) * sz;
  float w1 = v10 + (v11 - v10) * sz;
  return w0 + (w1 - w0) * sy;
}

static int SurfaceHeight(uint64_t seed, int x, int z) {
  float n =
      ValueNoise2(seed, (float)x * 0.06f, (float)z * 0.06f) * 0.8f +
      ValueNoise2(seed, (float)x * 0.18f + 31.7f, (float)z * 0.18f + 31.7f) *
          0.2f;
  float h = (n - 0.5f) * 10.0f;
  return (int)floorf(h);
}

static int DirtDepth(uint64_t seed, int x, int z) {
  return 3 + (int)(Hash01(seed, x, 7777, z) * 3.0f);
}

static bool IsCave(uint64_t seed, int x, int y, int z, int surface) {
  float fx = (float)x * 0.08f + 500.0f;
  float fy = (float)y * 0.12f + 500.0f;
  float fz = (float)z * 0.08f + 500.0f;
  float t = (y >= surface - 2) ? 0.60f : 0.66f;
  float a = ValueNoise3(seed, fx, fy, fz);
  if (a <= t)
    return false;
  float b = ValueNoise3(seed, fx + 137.0f, fy + 91.0f, fz + 53.0f);
  return b > t;
}

static void QueueJob(WorldStream *stream, int type, int cx, int cz) {
  JobNode *job = malloc(sizeof(*job));
  if (job == NULL)
    return;
  job->type = type;
  job->cx = cx;
  job->cz = cz;
  job->next = NULL;
  if (stream->jobTail != NULL) {
    stream->jobTail->next = job;
  } else {
    stream->jobHead = job;
  }
  stream->jobTail = job;
  PlatformCondSignal(&stream->cond);
}

static JobNode *PopJob(WorldStream *stream) {
  JobNode *job = stream->jobHead;
  if (job == NULL)
    return NULL;
  stream->jobHead = job->next;
  if (stream->jobHead == NULL)
    stream->jobTail = NULL;
  job->next = NULL;
  return job;
}

static void PushCompleted(WorldStream *stream, CompletedNode *node) {
  node->next = NULL;
  if (stream->doneTail != NULL) {
    stream->doneTail->next = node;
  } else {
    stream->doneHead = node;
  }
  stream->doneTail = node;
}

static CompletedNode *PopCompleted(WorldStream *stream) {
  CompletedNode *node = stream->doneHead;
  if (node == NULL)
    return NULL;
  stream->doneHead = node->next;
  if (stream->doneHead == NULL)
    stream->doneTail = NULL;
  node->next = NULL;
  return node;
}

void QueueMesh(World *world, Chunk *chunk) {
  if (chunk->meshQueued)
    return;
  chunk->meshQueued = true;
  QueueJob(world->stream, JOB_MESH, chunk->chunkX, chunk->chunkZ);
}

static void EnqueueIfMissing(World *world, int cx, int cz) {
  if (ChunkMap_Find(world, cx, cz) != NULL)
    return;
  Chunk *chunk = calloc(1, sizeof(*chunk));
  if (chunk == NULL)
    return;
  chunk->chunkX = cx;
  chunk->chunkZ = cz;
  chunk->state = CHUNK_QUEUED;
  chunk->blockVersion = 0;
  ChunkMap_Insert(world, chunk);
  World_ReattachChunkStatesLocked(world, chunk);
  QueueJob(world->stream, JOB_TERRAIN, cx, cz);
}

static void PruneFarChunksLocked(World *world, int pcx, int pcz) {
  int rd = world->render_distance;
  Chunk **farChunks = malloc(
      sizeof(Chunk *) * (size_t)(world->capacity > 0 ? world->capacity : 1));
  int farCount = 0;
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL)
      continue;
    if (!c->meshing &&
        ChebyshevDistance(c->chunkX, c->chunkZ, pcx, pcz) > rd + 1) {
      farChunks[farCount++] = c;
    }
  }
  for (int i = 0; i < farCount; i++) {
    Chunk *c = farChunks[i];
    int idx = ChunkMap_FindIndex(world, c->chunkX, c->chunkZ);
    if (idx >= 0)
      ChunkMap_RemoveAt(world, idx);
    World_DetachChunkStatesLocked(world, c);
  }
  if (farCount > 0)
    TickRemoveChunksLocked(world, (const Chunk *const *)farChunks, farCount);
  for (int i = 0; i < farCount; i++) {
    Chunk *c = farChunks[i];
    if (c->state == CHUNK_LOADED && c->model.meshes != NULL) {
      UnloadModel(c->model);
    }
    free(c->tickables);
    free(c->tint);
    free(c->aux);
    if (c->states != NULL) {
      size_t n = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
      for (size_t k = 0; k < n; k++)
        BlockStateFree(c->states[k]);
      free(c->states);
    }
    free(c);
  }
  free(farChunks);
}

static void RescanAround(World *world, int pcx, int pcz) {
  WORLD_LOCK(world);
  int rd = world->render_distance;
  for (int r = 0; r <= rd; r++) {
    if (r == 0) {
      EnqueueIfMissing(world, pcx, pcz);
      continue;
    }
    for (int x = -r; x <= r; x++) {
      EnqueueIfMissing(world, pcx + x, pcz - r);
      EnqueueIfMissing(world, pcx + x, pcz + r);
    }
    for (int z = -r + 1; z <= r - 1; z++) {
      EnqueueIfMissing(world, pcx - r, pcz + z);
      EnqueueIfMissing(world, pcx + r, pcz + z);
    }
  }
  PruneFarChunksLocked(world, pcx, pcz);
  WORLD_UNLOCK(world);
}

typedef struct {
  int *items;
  int count;
  int cap;
  int *posKeys;
  int *posVals;
  int posCap;
} EditBucket;

typedef struct {
  int cx, cz;
  bool used;
  EditBucket bucket;
} EditBucketSlot;

struct EditIndex {
  EditBucketSlot *slots;
  int capacity;
  int count;
};

static uint32_t EditPosHash(int key) {
  uint32_t h = (uint32_t)key * 2654435761u;
  return h ^ (h >> 16);
}

static void EditBucketPosGrow(EditBucket *b) {
  int nc = b->posCap == 0 ? 64 : b->posCap * 2;
  int *nk = malloc((size_t)nc * sizeof(int));
  int *nv = malloc((size_t)nc * sizeof(int));
  if (nk == NULL || nv == NULL) {
    free(nk);
    free(nv);
    return;
  }
  for (int i = 0; i < nc; i++)
    nk[i] = -1;
  uint32_t mask = (uint32_t)nc - 1;
  for (int i = 0; i < b->posCap; i++) {
    if (b->posKeys[i] < 0)
      continue;
    uint32_t idx = EditPosHash(b->posKeys[i]) & mask;
    while (nk[idx] >= 0)
      idx = (idx + 1) & mask;
    nk[idx] = b->posKeys[i];
    nv[idx] = b->posVals[i];
  }
  free(b->posKeys);
  free(b->posVals);
  b->posKeys = nk;
  b->posVals = nv;
  b->posCap = nc;
}

static void EditBucketPosInsert(EditBucket *b, int key, int val) {
  if (b->posCap == 0 || (b->count + 1) * 10 >= b->posCap * 7)
    EditBucketPosGrow(b);
  if (b->posCap == 0)
    return;
  uint32_t mask = (uint32_t)b->posCap - 1;
  uint32_t idx = EditPosHash(key) & mask;
  while (b->posKeys[idx] >= 0 && b->posKeys[idx] != key)
    idx = (idx + 1) & mask;
  b->posKeys[idx] = key;
  b->posVals[idx] = val;
}

static int EditBucketPosFind(EditBucket *b, int key) {
  if (b->posCap == 0)
    return -1;
  uint32_t mask = (uint32_t)b->posCap - 1;
  uint32_t idx = EditPosHash(key) & mask;
  for (;;) {
    if (b->posKeys[idx] < 0)
      return -1;
    if (b->posKeys[idx] == key)
      return b->posVals[idx];
    idx = (idx + 1) & mask;
  }
}

static void EditBucket_Push(EditBucket *b, int index) {
  if (b->count == b->cap) {
    int nc = b->cap == 0 ? 8 : b->cap * 2;
    int *ni = realloc(b->items, (size_t)nc * sizeof(int));
    if (ni == NULL)
      return;
    b->items = ni;
    b->cap = nc;
  }
  b->items[b->count++] = index;
}

static void EditIndex_Rehash(struct EditIndex *ei, int newCap) {
  EditBucketSlot *old = ei->slots;
  int oldCap = ei->capacity;
  EditBucketSlot *slots = calloc((size_t)newCap, sizeof(EditBucketSlot));
  if (slots == NULL)
    return;
  ei->slots = slots;
  ei->capacity = newCap;
  uint32_t mask = (uint32_t)newCap - 1;
  for (int i = 0; i < oldCap; i++) {
    if (!old[i].used)
      continue;
    uint32_t idx = ChunkMap_Hash(old[i].cx, old[i].cz) & mask;
    while (ei->slots[idx].used)
      idx = (idx + 1) & mask;
    ei->slots[idx] = old[i];
  }
  free(old);
}

static EditBucket *EditIndex_Find(struct EditIndex *ei, int cx, int cz) {
  if (ei == NULL || ei->capacity == 0)
    return NULL;
  uint32_t mask = (uint32_t)ei->capacity - 1;
  uint32_t idx = ChunkMap_Hash(cx, cz) & mask;
  for (;;) {
    EditBucketSlot *s = &ei->slots[idx];
    if (!s->used)
      return NULL;
    if (s->cx == cx && s->cz == cz)
      return &s->bucket;
    idx = (idx + 1) & mask;
  }
}

static EditBucket *EditIndex_FindOrCreate(struct EditIndex *ei, int cx,
                                          int cz) {
  if (ei == NULL)
    return NULL;
  if (ei->capacity == 0 || (ei->count + 1) * 10 >= ei->capacity * 7) {
    int nc = ei->capacity == 0 ? 64 : ei->capacity * 2;
    EditIndex_Rehash(ei, nc);
    if (ei->capacity == 0)
      return NULL;
  }
  uint32_t mask = (uint32_t)ei->capacity - 1;
  uint32_t idx = ChunkMap_Hash(cx, cz) & mask;
  for (;;) {
    EditBucketSlot *s = &ei->slots[idx];
    if (!s->used) {
      s->used = true;
      s->cx = cx;
      s->cz = cz;
      s->bucket = (EditBucket){0};
      ei->count++;
      return &s->bucket;
    }
    if (s->cx == cx && s->cz == cz)
      return &s->bucket;
    idx = (idx + 1) & mask;
  }
}

static void EditIndex_Free(struct EditIndex *ei) {
  if (ei == NULL)
    return;
  for (int i = 0; i < ei->capacity; i++)
    if (ei->slots[i].used) {
      free(ei->slots[i].bucket.items);
      free(ei->slots[i].bucket.posKeys);
      free(ei->slots[i].bucket.posVals);
    }
  free(ei->slots);
  free(ei);
}

void RecordEdit(World *world, int x, int y, int z, BlockId id) {
  world->editCounter++;
  if (world->editIndex == NULL)
    world->editIndex = calloc(1, sizeof(*world->editIndex));
  EditBucket *bucket =
      world->editIndex ? EditIndex_FindOrCreate(world->editIndex, ChunkCoord(x),
                                                ChunkCoord(z))
                       : NULL;
  int posKey = -1;
  if (y >= WORLD_HEIGHT_BASE && y < WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    posKey = (int)BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE,
                                  LocalCoord(z));
  if (bucket != NULL && posKey >= 0) {
    int found = EditBucketPosFind(bucket, posKey);
    if (found >= 0 && found < world->editCount) {
      Edit *e = &world->edits[found];
      if (e->x == x && e->y == y && e->z == z) {
        e->id = id;
        return;
      }
    }
  }
  if (world->editCount == world->editCap) {
    int newCap = world->editCap == 0 ? 16 : world->editCap * 2;
    Edit *edits = realloc(world->edits, (size_t)newCap * sizeof(Edit));
    if (edits == NULL)
      return;
    world->edits = edits;
    world->editCap = newCap;
  }
  Edit *e = &world->edits[world->editCount++];
  e->x = x;
  e->y = y;
  e->z = z;
  e->id = id;
  if (bucket != NULL) {
    EditBucket_Push(bucket, world->editCount - 1);
    if (posKey >= 0)
      EditBucketPosInsert(bucket, posKey, world->editCount - 1);
  }
}

int BlockAtRel(const Chunk *nb[3][3], int rx, int iy, int rz) {
  if (iy < 0 || iy >= WORLD_HEIGHT)
    return 0;
  int cx = rx < 0 ? 0 : (rx >= CHUNK_SIZE ? 2 : 1);
  int cz = rz < 0 ? 0 : (rz >= CHUNK_SIZE ? 2 : 1);
  const Chunk *c = nb[cx][cz];
  if (c == NULL)
    return 0;
  int lx = rx < 0 ? CHUNK_SIZE - 1 : (rx >= CHUNK_SIZE ? 0 : rx);
  int lz = rz < 0 ? CHUNK_SIZE - 1 : (rz >= CHUNK_SIZE ? 0 : rz);
  return c->blocks[lx][iy][lz];
}

static BlockState *MeshNeighborState(const Chunk *nb[3][3], int rx, int iy,
                                     int rz) {
  if (iy < 0 || iy >= WORLD_HEIGHT)
    return NULL;
  int cx = rx < 0 ? 0 : (rx >= CHUNK_SIZE ? 2 : 1);
  int cz = rz < 0 ? 0 : (rz >= CHUNK_SIZE ? 2 : 1);
  const Chunk *c = nb[cx][cz];
  if (c == NULL || c->states == NULL)
    return NULL;
  int lx = rx < 0 ? CHUNK_SIZE - 1 : (rx >= CHUNK_SIZE ? 0 : rx);
  int lz = rz < 0 ? CHUNK_SIZE - 1 : (rz >= CHUNK_SIZE ? 0 : rz);
  return (BlockState *)c->states[BlockStateIndex(lx, iy, lz)];
}

static bool MeshStateCtrl(BlockState *st, int *outX, int *outY, int *outZ) {
  if (st == NULL)
    return false;
  int32_t vx = BlockState_GetInt(st, BLOCK_CTRL_X_KEY, INT32_MIN);
  int32_t vy = BlockState_GetInt(st, BLOCK_CTRL_Y_KEY, INT32_MIN);
  int32_t vz = BlockState_GetInt(st, BLOCK_CTRL_Z_KEY, INT32_MIN);
  if (vx == INT32_MIN || vy == INT32_MIN || vz == INT32_MIN)
    return false;
  *outX = vx;
  *outY = vy;
  *outZ = vz;
  return true;
}

static BlockId MeshBusSkin(World *world, const Chunk *nb[3][3], int x, int iy,
                           int z, int gx, int gy, int gz, int busFacing,
                           BlockId busId, int *outFacing) {
  static const int dirs[6][3] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                                 {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
  *outFacing = busFacing;
  BlockType *selfBt = Block_GetType(busId);
  if (selfBt != NULL && selfBt->busKind == BUS_PROVIDENCE)
    return BLOCK_AIR;
  int ccx = 0, ccy = 0, ccz = 0;
  bool hasCtrl = false;
  if (world != NULL) {
    WORLD_LOCK(world);
    hasCtrl = MeshStateCtrl(MeshNeighborState(nb, x, iy, z), &ccx, &ccy, &ccz);
    WORLD_UNLOCK(world);
  }
  if (hasCtrl) {
    for (int pass = 0; pass < 2; pass++) {
      for (int d = 0; d < 6; d++) {
        int nx = x + dirs[d][0];
        int ny = iy + dirs[d][1];
        int nz = z + dirs[d][2];
        BlockId nid = (BlockId)BlockAtRel(nb, nx, ny, nz);
        if (nid == BLOCK_AIR)
          continue;
        BlockType *nbt = Block_GetType(nid);
        if (nbt == NULL || nbt->busKind != BUS_NONE)
          continue;
        int ncx = 0, ncy = 0, ncz = 0;
        bool nHasCtrl = false, nHasState = false;
        int nFacing = 0;
        if (world != NULL) {
          WORLD_LOCK(world);
          BlockState *nst = MeshNeighborState(nb, nx, ny, nz);
          nHasState = nst != NULL;
          nHasCtrl = MeshStateCtrl(nst, &ncx, &ncy, &ncz);
          if (nst != NULL)
            nFacing = BlockFacing_Normalize(
                BlockState_GetInt(nst, BLOCK_FACING_KEY, 0));
          WORLD_UNLOCK(world);
        }
        if (pass == 0) {
          if (!nHasCtrl)
            continue;
          if (ncx != ccx || ncy != ccy || ncz != ccz)
            continue;
        } else {
          if (gx + dirs[d][0] != ccx || gy + dirs[d][1] != ccy ||
              gz + dirs[d][2] != ccz)
            continue;
        }
        if (nHasState)
          *outFacing = nFacing;
        return nid;
      }
    }
  }
  static BlockId tierSkin[VOLT_COUNT];
  static bool tierTried[VOLT_COUNT];
  const MachineDef *busDef = Block_GetMachineDef(busId);
  if (busDef != NULL && busDef->voltageTier < VOLT_COUNT) {
    int t = busDef->voltageTier;
    if (!tierTried[t]) {
      const char *tn = VoltageTier_Name((VoltageTier)t);
      if (tn != NULL) {
        char casingName[64];
        snprintf(casingName, sizeof(casingName), "%s Machine Casing", tn);
        tierSkin[t] = Block_FromName(casingName);
      }
      tierTried[t] = true;
    }
    if (tierSkin[t] != BLOCK_AIR)
      return tierSkin[t];
  }
  static BlockId oakId = BLOCK_AIR;
  static bool oakTried = false;
  if (!oakTried) {
    oakId = Block_FromName("Oak Log");
    oakTried = true;
  }
  return oakId;
}

static bool SolidAt(const Chunk *nb[3][3], int rx, int iy, int rz) {
  BlockId id = (BlockId)BlockAtRel(nb, rx, iy, rz);
  return id != BLOCK_AIR && Block_GetShape(id) == BLOCK_SHAPE_CUBE;
}

static bool FaceVisibleAt(const Chunk *nb[3][3], int rx, int iy, int rz) {
  BlockId id = (BlockId)BlockAtRel(nb, rx, iy, rz);
  return id == BLOCK_AIR || Block_GetShape(id) != BLOCK_SHAPE_CUBE ||
         Block_IsTransparent(id);
}

static int AO_XZ(const Chunk *nb[3][3], int x, int iy, int z, int ox, int oz) {
  int s1 = SolidAt(nb, x + ox, iy, z);
  int s2 = SolidAt(nb, x, iy, z + oz);
  int c = SolidAt(nb, x + ox, iy, z + oz);
  if (s1 && s2)
    return 0;
  return 3 - (s1 + s2 + c);
}

static int AO_YZ(const Chunk *nb[3][3], int x, int iy, int z, int oy, int oz) {
  int s1 = SolidAt(nb, x, iy + oy, z);
  int s2 = SolidAt(nb, x, iy, z + oz);
  int c = SolidAt(nb, x, iy + oy, z + oz);
  if (s1 && s2)
    return 0;
  return 3 - (s1 + s2 + c);
}

static int AO_XY(const Chunk *nb[3][3], int x, int iy, int z, int ox, int oy) {
  int s1 = SolidAt(nb, x + ox, iy, z);
  int s2 = SolidAt(nb, x, iy + oy, z);
  int c = SolidAt(nb, x + ox, iy + oy, z);
  if (s1 && s2)
    return 0;
  return 3 - (s1 + s2 + c);
}

void PushFaceTinted(Vector3 *vertices, Vector3 *normals, float *texcoords,
                    unsigned char *colors, int *vertCount, Vector3 bl,
                    Vector3 br, Vector3 tr, Vector3 tl, Vector3 norm,
                    FaceUV fuv, int aoBL, int aoBR, int aoTR, int aoTL,
                    float faceShade, int tintR, int tintG, int tintB) {
  float aoShade[4] = {0.45f, 0.65f, 0.82f, 1.0f};

  Vector3 cornerPos[4] = {bl, br, tr, tl};
  float cornerUV[4][2] = {
      {fuv.u0, fuv.v1}, {fuv.u1, fuv.v1}, {fuv.u1, fuv.v0}, {fuv.u0, fuv.v0}};
  int cornerAO[4] = {aoBL, aoBR, aoTR, aoTL};
  unsigned char cornerCol[4][3];
  for (int i = 0; i < 4; i++) {
    float base = 255.0f * faceShade * aoShade[cornerAO[i]];
    cornerCol[i][0] = (unsigned char)(base * (float)tintR / 255.0f);
    cornerCol[i][1] = (unsigned char)(base * (float)tintG / 255.0f);
    cornerCol[i][2] = (unsigned char)(base * (float)tintB / 255.0f);
  }

  int flip = (aoBL + aoTR) > (aoBR + aoTL);
  int idx[6] = {0, 1, 2, 0, 2, 3};
  if (flip) {
    int f[6] = {0, 1, 3, 1, 2, 3};
    memcpy(idx, f, sizeof(idx));
  }

  for (int i = 0; i < 6; i++) {
    int c = idx[i];
    int vc = *vertCount;
    vertices[vc] = cornerPos[c];
    normals[vc] = norm;
    texcoords[vc * 2 + 0] = cornerUV[c][0];
    texcoords[vc * 2 + 1] = cornerUV[c][1];
    colors[vc * 4 + 0] = cornerCol[c][0];
    colors[vc * 4 + 1] = cornerCol[c][1];
    colors[vc * 4 + 2] = cornerCol[c][2];
    colors[vc * 4 + 3] = 255;
    (*vertCount)++;
  }
}

void PushFace(Vector3 *vertices, Vector3 *normals, float *texcoords,
              unsigned char *colors, int *vertCount, Vector3 bl, Vector3 br,
              Vector3 tr, Vector3 tl, Vector3 norm, FaceUV fuv, int aoBL,
              int aoBR, int aoTR, int aoTL, float faceShade, int tint) {
  PushFaceTinted(vertices, normals, texcoords, colors, vertCount, bl, br, tr,
                 tl, norm, fuv, aoBL, aoBR, aoTR, aoTL, faceShade, tint, tint,
                 tint);
}

static const int ctmFaceDirs[6][4][3] = {
    {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1}},
    {{1, 0, 0}, {-1, 0, 0}, {0, 0, -1}, {0, 0, 1}},
    {{0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, 1, 0}},
    {{0, 0, -1}, {0, 0, 1}, {0, -1, 0}, {0, 1, 0}},
    {{1, 0, 0}, {-1, 0, 0}, {0, -1, 0}, {0, 1, 0}},
    {{-1, 0, 0}, {1, 0, 0}, {0, -1, 0}, {0, 1, 0}},
};

static uint8_t CTMMask(const Chunk *nb[3][3], int x, int iy, int z, int face,
                       BlockId self) {
  uint8_t mask = 0;
  for (int k = 0; k < 4; k++)
    if ((BlockId)BlockAtRel(nb, x + ctmFaceDirs[face][k][0],
                            iy + ctmFaceDirs[face][k][1],
                            z + ctmFaceDirs[face][k][2]) == self)
      mask |= (uint8_t)(1u << k);
  return mask;
}

static CompletedNode *BuildMeshData(World *meshWorld, Chunk *chunk,
                                    const Chunk *nb[3][3],
                                    const uint8_t *facingSnap,
                                    const uint16_t *faceModeSnap) {
  int connectableCount = 0;
  int overlayCount = 0;
  int exposedCount = 0;
  for (int cx = 0; cx < CHUNK_SIZE; cx++)
    for (int cy = 0; cy < WORLD_HEIGHT; cy++)
      for (int cz = 0; cz < CHUNK_SIZE; cz++) {
        BlockId cellId = chunk->blocks[cx][cy][cz];
        if (Block_IsConnectable(cellId)) {
          connectableCount++;
        } else if (cellId != BLOCK_AIR) {
          if (Block_HasOverlayTex(cellId))
            overlayCount++;
          if ((cy == WORLD_HEIGHT - 1) || FaceVisibleAt(nb, cx, cy + 1, cz) ||
              FaceVisibleAt(nb, cx, cy - 1, cz) ||
              FaceVisibleAt(nb, cx - 1, cy, cz) ||
              FaceVisibleAt(nb, cx + 1, cy, cz) ||
              FaceVisibleAt(nb, cx, cy, cz + 1) ||
              FaceVisibleAt(nb, cx, cy, cz - 1))
            exposedCount++;
        }
      }
  int maxVerts = exposedCount * 36 + connectableCount * 144 + overlayCount * 6;
  if (maxVerts <= 0)
    maxVerts = 36;
  Vector3 *vertices = malloc((size_t)maxVerts * sizeof(Vector3));
  Vector3 *normals = malloc((size_t)maxVerts * sizeof(Vector3));
  float *texcoords = malloc((size_t)maxVerts * 2 * sizeof(float));
  unsigned char *colors = malloc((size_t)maxVerts * 4 * sizeof(unsigned char));
  int vertCount = 0;

  int chunkBaseX = chunk->chunkX * CHUNK_SIZE;
  int chunkBaseZ = chunk->chunkZ * CHUNK_SIZE;

  for (int x = 0; x < CHUNK_SIZE; x++) {
    for (int iy = 0; iy < WORLD_HEIGHT; iy++) {
      int y = iy + WORLD_HEIGHT_BASE;
      for (int z = 0; z < CHUNK_SIZE; z++) {
        BlockId blockId = chunk->blocks[x][iy][z];
        if (blockId == BLOCK_AIR)
          continue;

        int gx = chunkBaseX + x;
        int gz = chunkBaseZ + z;
        uint8_t ctmMask[6] = {0};
        BlockType *ctmType = Block_GetType(blockId);
        bool ctm = Block_IsDecor(ctmType);
        if (ctm)
          for (int f = 0; f < 6; f++)
            ctmMask[f] = CTMMask(nb, x, iy, z, f, blockId);
        bool faceTop =
            (iy == WORLD_HEIGHT - 1) || FaceVisibleAt(nb, x, iy + 1, z);
        bool faceBottom =
            (y != WORLD_HEIGHT_BASE) && FaceVisibleAt(nb, x, iy - 1, z);
        bool faceLeft = FaceVisibleAt(nb, x - 1, iy, z);
        bool faceRight = FaceVisibleAt(nb, x + 1, iy, z);
        bool faceFront = FaceVisibleAt(nb, x, iy, z + 1);
        bool faceBack = FaceVisibleAt(nb, x, iy, z - 1);

        int tint = 255;
        if (chunk->tint != NULL)
          tint = chunk->tint[((x * WORLD_HEIGHT) + iy) * CHUNK_SIZE + z];

        float fx = (float)gx;
        float fy = (float)y;
        float fz = (float)gz;

        if (Block_IsConnectable(blockId)) {
          Connectable_PushMesh(vertices, normals, texcoords, colors, &vertCount,
                               nb, x, iy, z, blockId, fx, fy, fz, tint,
                               faceModeSnap);
          continue;
        }

        int facing = 0;
        if (facingSnap != NULL) {
          facing = facingSnap[BlockStateIndex(x, iy, z)];
        } else if (meshWorld != NULL && chunk->states != NULL) {
          WORLD_LOCK(meshWorld);
          BlockState *bst = chunk->states[BlockStateIndex(x, iy, z)];
          if (bst != NULL)
            facing = BlockState_GetInt(bst, BLOCK_FACING_KEY, 0);
          WORLD_UNLOCK(meshWorld);
        }
        facing = BlockFacing_Normalize(facing);

        int tfLeft = BlockFacing_TextureFace((BlockFacing)facing, 2);
        int tfRight = BlockFacing_TextureFace((BlockFacing)facing, 3);
        int tfFront = BlockFacing_TextureFace((BlockFacing)facing, 4);
        int tfBack = BlockFacing_TextureFace((BlockFacing)facing, 5);

        FaceUV uvTop = Block_GetFaceUV(blockId, 0);
        FaceUV uvBottom = Block_GetFaceUV(blockId, 1);
        FaceUV uvLeft = Block_GetFaceUV(blockId, tfLeft);
        FaceUV uvRight = Block_GetFaceUV(blockId, tfRight);
        FaceUV uvFront = Block_GetFaceUV(blockId, tfFront);
        FaceUV uvBack = Block_GetFaceUV(blockId, tfBack);
        if (ctm) {
          int inset = ctmType->ctmInset;
          uvTop = Block_InsetFaceUV(uvTop, ctmMask[0], inset);
          uvBottom = Block_InsetFaceUV(uvBottom, ctmMask[1], inset);
          uvLeft = Block_InsetFaceUV(uvLeft, ctmMask[2], inset);
          uvRight = Block_InsetFaceUV(uvRight, ctmMask[3], inset);
          uvFront = Block_InsetFaceUV(uvFront, ctmMask[4], inset);
          uvBack = Block_InsetFaceUV(uvBack, ctmMask[5], inset);
        }
        const float overlayEps = 0.002f;
        bool hasOverlay = Block_HasOverlayTex(blockId);
        FaceUV overlayUV =
            hasOverlay ? Block_GetOverlayUV(blockId) : (FaceUV){0};
        {
          BlockType *bt = Block_GetType(blockId);
          if (bt != NULL && bt->busKind != BUS_NONE) {
            int skinFacing = facing;
            BlockId skinId = MeshBusSkin(meshWorld, nb, x, iy, z, gx, y, gz,
                                         facing, blockId, &skinFacing);
            if (skinId != BLOCK_AIR) {
              int sTfLeft = BlockFacing_TextureFace(
                  (BlockFacing)BlockFacing_Normalize(skinFacing), 2);
              int sTfRight = BlockFacing_TextureFace(
                  (BlockFacing)BlockFacing_Normalize(skinFacing), 3);
              int sTfFront = BlockFacing_TextureFace(
                  (BlockFacing)BlockFacing_Normalize(skinFacing), 4);
              int sTfBack = BlockFacing_TextureFace(
                  (BlockFacing)BlockFacing_Normalize(skinFacing), 5);
              uvTop = Block_GetFaceUV(skinId, 0);
              uvBottom = Block_GetFaceUV(skinId, 1);
              uvRight = Block_GetFaceUV(skinId, sTfRight);
              uvLeft = Block_GetFaceUV(skinId, sTfLeft);
              uvFront = Block_GetFaceUV(skinId, sTfFront);
              uvBack = Block_GetFaceUV(skinId, sTfBack);
            }
          }
        }

        if (faceTop) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx, fy + 1.0f, fz + 1.0f},
              (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f},
              (Vector3){fx + 1.0f, fy + 1.0f, fz}, (Vector3){fx, fy + 1.0f, fz},
              (Vector3){0, 1, 0}, uvTop, AO_XZ(nb, x, iy + 1, z, -1, +1),
              AO_XZ(nb, x, iy + 1, z, +1, +1), AO_XZ(nb, x, iy + 1, z, +1, -1),
              AO_XZ(nb, x, iy + 1, z, -1, -1), 1.0f, tint);
        }
        if (faceBottom) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx, fy, fz}, (Vector3){fx + 1.0f, fy, fz},
              (Vector3){fx + 1.0f, fy, fz + 1.0f}, (Vector3){fx, fy, fz + 1.0f},
              (Vector3){0, -1, 0}, uvBottom, AO_XZ(nb, x, iy - 1, z, -1, -1),
              AO_XZ(nb, x, iy - 1, z, +1, -1), AO_XZ(nb, x, iy - 1, z, +1, +1),
              AO_XZ(nb, x, iy - 1, z, -1, +1), 0.5f, tint);
        }
        if (faceLeft) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx, fy, fz}, (Vector3){fx, fy, fz + 1.0f},
              (Vector3){fx, fy + 1.0f, fz + 1.0f}, (Vector3){fx, fy + 1.0f, fz},
              (Vector3){-1, 0, 0}, uvLeft, AO_YZ(nb, x - 1, iy, z, -1, -1),
              AO_YZ(nb, x - 1, iy, z, -1, +1), AO_YZ(nb, x - 1, iy, z, +1, +1),
              AO_YZ(nb, x - 1, iy, z, +1, -1), 0.72f, tint);
          if (tfLeft == 3 && hasOverlay) {
            PushFace(vertices, normals, texcoords, colors, &vertCount,
                     (Vector3){fx - overlayEps, fy, fz},
                     (Vector3){fx - overlayEps, fy, fz + 1.0f},
                     (Vector3){fx - overlayEps, fy + 1.0f, fz + 1.0f},
                     (Vector3){fx - overlayEps, fy + 1.0f, fz},
                     (Vector3){-1, 0, 0}, overlayUV,
                     AO_YZ(nb, x - 1, iy, z, -1, -1),
                     AO_YZ(nb, x - 1, iy, z, -1, +1),
                     AO_YZ(nb, x - 1, iy, z, +1, +1),
                     AO_YZ(nb, x - 1, iy, z, +1, -1), 0.72f, tint);
          }
        }
        if (faceRight) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx + 1.0f, fy, fz + 1.0f}, (Vector3){fx + 1.0f, fy, fz},
              (Vector3){fx + 1.0f, fy + 1.0f, fz},
              (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}, (Vector3){1, 0, 0},
              uvRight, AO_YZ(nb, x + 1, iy, z, -1, +1),
              AO_YZ(nb, x + 1, iy, z, -1, -1), AO_YZ(nb, x + 1, iy, z, +1, -1),
              AO_YZ(nb, x + 1, iy, z, +1, +1), 0.72f, tint);
          if (tfRight == 3 && hasOverlay) {
            PushFace(vertices, normals, texcoords, colors, &vertCount,
                     (Vector3){fx + 1.0f + overlayEps, fy, fz + 1.0f},
                     (Vector3){fx + 1.0f + overlayEps, fy, fz},
                     (Vector3){fx + 1.0f + overlayEps, fy + 1.0f, fz},
                     (Vector3){fx + 1.0f + overlayEps, fy + 1.0f, fz + 1.0f},
                     (Vector3){1, 0, 0}, overlayUV,
                     AO_YZ(nb, x + 1, iy, z, -1, +1),
                     AO_YZ(nb, x + 1, iy, z, -1, -1),
                     AO_YZ(nb, x + 1, iy, z, +1, -1),
                     AO_YZ(nb, x + 1, iy, z, +1, +1), 0.72f, tint);
          }
        }
        if (faceFront) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx, fy, fz + 1.0f}, (Vector3){fx + 1.0f, fy, fz + 1.0f},
              (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f},
              (Vector3){fx, fy + 1.0f, fz + 1.0f}, (Vector3){0, 0, 1}, uvFront,
              AO_XY(nb, x, iy, z + 1, -1, -1), AO_XY(nb, x, iy, z + 1, +1, -1),
              AO_XY(nb, x, iy, z + 1, +1, +1), AO_XY(nb, x, iy, z + 1, -1, +1),
              0.88f, tint);
          if (tfFront == 3 && hasOverlay) {
            PushFace(vertices, normals, texcoords, colors, &vertCount,
                     (Vector3){fx, fy, fz + 1.0f + overlayEps},
                     (Vector3){fx + 1.0f, fy, fz + 1.0f + overlayEps},
                     (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f + overlayEps},
                     (Vector3){fx, fy + 1.0f, fz + 1.0f + overlayEps},
                     (Vector3){0, 0, 1}, overlayUV,
                     AO_XY(nb, x, iy, z + 1, -1, -1),
                     AO_XY(nb, x, iy, z + 1, +1, -1),
                     AO_XY(nb, x, iy, z + 1, +1, +1),
                     AO_XY(nb, x, iy, z + 1, -1, +1), 0.88f, tint);
          }
        }
        if (faceBack) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx + 1.0f, fy, fz}, (Vector3){fx, fy, fz},
              (Vector3){fx, fy + 1.0f, fz}, (Vector3){fx + 1.0f, fy + 1.0f, fz},
              (Vector3){0, 0, -1}, uvBack, AO_XY(nb, x, iy, z - 1, +1, -1),
              AO_XY(nb, x, iy, z - 1, -1, -1), AO_XY(nb, x, iy, z - 1, -1, +1),
              AO_XY(nb, x, iy, z - 1, +1, +1), 0.88f, tint);
          if (tfBack == 3 && hasOverlay) {
            PushFace(vertices, normals, texcoords, colors, &vertCount,
                     (Vector3){fx + 1.0f, fy, fz - overlayEps},
                     (Vector3){fx, fy, fz - overlayEps},
                     (Vector3){fx, fy + 1.0f, fz - overlayEps},
                     (Vector3){fx + 1.0f, fy + 1.0f, fz - overlayEps},
                     (Vector3){0, 0, -1}, overlayUV,
                     AO_XY(nb, x, iy, z - 1, +1, -1),
                     AO_XY(nb, x, iy, z - 1, -1, -1),
                     AO_XY(nb, x, iy, z - 1, -1, +1),
                     AO_XY(nb, x, iy, z - 1, +1, +1), 0.88f, tint);
          }
        }
      }
    }
  }

  if (vertCount > 0) {
    Vector3 *nv = realloc(vertices, (size_t)vertCount * sizeof(Vector3));
    if (nv != NULL)
      vertices = nv;
    Vector3 *nn = realloc(normals, (size_t)vertCount * sizeof(Vector3));
    if (nn != NULL)
      normals = nn;
    float *nt = realloc(texcoords, (size_t)vertCount * 2 * sizeof(float));
    if (nt != NULL)
      texcoords = nt;
    unsigned char *nc =
        realloc(colors, (size_t)vertCount * 4 * sizeof(unsigned char));
    if (nc != NULL)
      colors = nc;
  } else {
    free(vertices);
    free(normals);
    free(texcoords);
    free(colors);
    vertices = NULL;
    normals = NULL;
    texcoords = NULL;
    colors = NULL;
  }

  CompletedNode *node = malloc(sizeof(*node));
  if (node == NULL) {
    free(vertices);
    free(normals);
    free(texcoords);
    free(colors);
    return NULL;
  }
  node->cx = chunk->chunkX;
  node->cz = chunk->chunkZ;
  node->vertices = vertices;
  node->normals = normals;
  node->texcoords = texcoords;
  node->colors = colors;
  node->vertCount = vertCount;
  node->version = chunk->blockVersion;
  node->next = NULL;
  return node;
}

static void ApplyEditsToChunk(World *world, Chunk *chunk) {
  EditBucket *bucket =
      EditIndex_Find(world->editIndex, chunk->chunkX, chunk->chunkZ);
  if (bucket == NULL)
    return;
  for (int i = 0; i < bucket->count; i++) {
    Edit *e = &world->edits[bucket->items[i]];
    if (e->y < WORLD_HEIGHT_BASE || e->y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    chunk
        ->blocks[LocalCoord(e->x)][e->y - WORLD_HEIGHT_BASE][LocalCoord(e->z)] =
        e->id;
  }
}

static void TreeSet(Chunk *chunk, int lx, int iy, int lz, BlockId id,
                    bool onlyAir) {
  if (lx < 0 || lx >= CHUNK_SIZE || lz < 0 || lz >= CHUNK_SIZE)
    return;
  if (iy < 0 || iy >= WORLD_HEIGHT)
    return;
  if (onlyAir && chunk->blocks[lx][iy][lz] != BLOCK_AIR)
    return;
  chunk->blocks[lx][iy][lz] = id;
}

static void PlaceOakTree(Chunk *chunk, int lx, int lz, int base, int height,
                         bool large) {
  BlockId logId = Block_FromName("Oak Log");
  BlockId leafId = Block_FromName("Oak Leaves");
  int top = base + height - 1;
  for (int k = 0; k < height; k++)
    TreeSet(chunk, lx, base + k, lz, logId, false);
  int layerMin = large ? -3 : -2;
  for (int dy = layerMin; dy <= 1; dy++) {
    int ly = top + dy;
    int r;
    if (large)
      r = dy <= -2 ? 3 : (dy <= 0 ? 2 : 1);
    else
      r = dy <= -1 ? 2 : 1;
    for (int dx = -r; dx <= r; dx++)
      for (int dz = -r; dz <= r; dz++) {
        if (dx == 0 && dz == 0 && dy < 1)
          continue;
        if ((dx == r || dx == -r) && (dz == r || dz == -r))
          continue;
        TreeSet(chunk, lx + dx, ly, lz + dz, leafId, true);
      }
  }
  TreeSet(chunk, lx, top + 1, lz, leafId, true);
}

static void PlaceTrees(uint64_t seed, Chunk *chunk) {
  uint32_t h0 = NoiseHash(seed, chunk->chunkX, chunk->chunkZ, 1337);
  int attempts = 0;
  if (h0 % 100 >= 30)
    attempts = 1 + (int)((h0 >> 8) % 3);
  int placedX[8], placedZ[8];
  int placed = 0;
  BlockId grassId = Block_FromName("Grass");
  for (int a = 0; a < attempts; a++) {
    uint32_t h = NoiseHash(seed, chunk->chunkX, chunk->chunkZ, 1337 + a * 7919);
    bool large = (h >> 24) % 100 < 12;
    int span = large ? CHUNK_SIZE - 8 : CHUNK_SIZE - 4;
    int lo = large ? 4 : 2;
    int lx = lo + (int)(h % (uint32_t)span);
    int lz = lo + (int)((h >> 8) % (uint32_t)span);
    bool tooClose = false;
    for (int p = 0; p < placed; p++) {
      int dx = placedX[p] - lx, dz = placedZ[p] - lz;
      if (dx < 0)
        dx = -dx;
      if (dz < 0)
        dz = -dz;
      if (dx < 3 && dz < 3) {
        tooClose = true;
        break;
      }
    }
    if (tooClose)
      continue;
    int gx = chunk->chunkX * CHUNK_SIZE + lx;
    int gz = chunk->chunkZ * CHUNK_SIZE + lz;
    int surface = SurfaceHeight(seed, gx, gz);
    if ((BlockId)chunk->blocks[lx][surface - WORLD_HEIGHT_BASE][lz] != grassId)
      continue;
    int base = surface + 1 - WORLD_HEIGHT_BASE;
    int height = large ? 8 + (int)((h >> 16) % 6) : 4 + (int)((h >> 16) % 3);
    PlaceOakTree(chunk, lx, lz, base, height, large);
    if (placed < 8) {
      placedX[placed] = lx;
      placedZ[placed] = lz;
      placed++;
    }
  }
}

static bool LeafChunkLoaded(World *world, int x, int z) {
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  return c != NULL && c->state != CHUNK_QUEUED;
}

static bool LeafHasLogNear(World *world, int x, int y, int z) {
  static BlockId logId = BLOCK_AIR;
  static BlockId leafId = BLOCK_AIR;
  if (logId == BLOCK_AIR) {
    logId = Block_FromName("Oak Log");
    leafId = Block_FromName("Oak Leaves");
  }
  const int corners[4][2] = {{-4, -4}, {4, -4}, {-4, 4}, {4, 4}};
  for (int i = 0; i < 4; i++)
    if (!LeafChunkLoaded(world, x + corners[i][0], z + corners[i][1]))
      return true;
  unsigned char seen[9][9][9];
  memset(seen, 0, sizeof(seen));
  int queue[729][3];
  unsigned char dist[729];
  int qh = 0, qt = 0;
  queue[qt][0] = x;
  queue[qt][1] = y;
  queue[qt][2] = z;
  dist[qt] = 0;
  qt++;
  seen[4][4][4] = 1;
  static const int D[6][3] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                              {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
  while (qh < qt) {
    int cx = queue[qh][0], cy = queue[qh][1], cz = queue[qh][2];
    int cd = dist[qh];
    qh++;
    if (cd >= 4)
      continue;
    for (int i = 0; i < 6; i++) {
      int nx = cx + D[i][0], ny = cy + D[i][1], nz = cz + D[i][2];
      int ox = nx - x + 4, oy = ny - y + 4, oz = nz - z + 4;
      if (ox < 0 || ox > 8 || oy < 0 || oy > 8 || oz < 0 || oz > 8)
        continue;
      if (seen[ox][oy][oz])
        continue;
      seen[ox][oy][oz] = 1;
      BlockId nid = (BlockId)World_GetBlock(world, nx, ny, nz);
      if (nid == logId)
        return true;
      if (nid == leafId && qt < 729) {
        queue[qt][0] = nx;
        queue[qt][1] = ny;
        queue[qt][2] = nz;
        dist[qt] = (unsigned char)(cd + 1);
        qt++;
      }
    }
  }
  return false;
}

static void LeafTick(World *world, int x, int y, int z, BlockId id,
                     uint64_t tickTime) {
  if ((BlockId)World_GetBlock(world, x, y, z) != id)
    return;
  int decay = World_BlockStateGetInt(world, x, y, z, LEAF_DECAY_KEY, 0);
  if (LeafHasLogNear(world, x, y, z)) {
    if (decay > 0)
      World_BlockStateSetInt(world, x, y, z, LEAF_DECAY_KEY, 0);
    return;
  }
  if (decay <= 0) {
    uint32_t r = NoiseHash(world->seed, x, z, y) ^ (uint32_t)tickTime;
    decay = 1 + (int)(r % 4);
    World_BlockStateSetInt(world, x, y, z, LEAF_DECAY_KEY, decay);
    World_ScheduleTickFor(world, x, y, z, id, 1);
    return;
  }
  decay--;
  if (decay > 0) {
    World_BlockStateSetInt(world, x, y, z, LEAF_DECAY_KEY, decay);
    World_ScheduleTickFor(world, x, y, z, id, 1);
    return;
  }
  World_BlockStateSetInt(world, x, y, z, LEAF_DECAY_KEY, 0);
  World_SetBlock(world, x, y, z, BLOCK_AIR);
  uint32_t r = NoiseHash(world->seed, x, z, y + 77);
  BlockType *bt = Block_GetType(id);
  if (bt != NULL && bt->bonusDrop != NULL && bt->bonusChance > 0 &&
      r % 100 < bt->bonusChance) {
    ItemId bonus = Item_FromName(bt->bonusDrop);
    if (bonus != ITEM_NONE)
      World_SpawnDrop(
          world, (Vector3){(float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f},
          bonus, 1);
  }
}

void World_RegisterLeafTick(void) {
  BlockId leafId = Block_FromName("Oak Leaves");
  if (leafId == BLOCK_AIR)
    return;
  BlockType *bt = Block_GetType(leafId);
  bt->tick = LeafTick;
  bt->tickOnNeighborChange = true;
}

static void GenerateTerrainInto(World *world, Chunk *chunk) {
  memset(chunk->blocks, 0, sizeof(chunk->blocks));
  BlockId grassId = Block_FromName("Grass");
  BlockId dirtId = Block_FromName("Dirt");
  BlockId stoneId = Block_FromName("Stone");
  for (int x = 0; x < CHUNK_SIZE; x++) {
    for (int z = 0; z < CHUNK_SIZE; z++) {
      int gx = chunk->chunkX * CHUNK_SIZE + x;
      int gz = chunk->chunkZ * CHUNK_SIZE + z;
      int surface = SurfaceHeight(world->seed, gx, gz);
      int dirt = DirtDepth(world->seed, gx, gz);

      for (int y = WORLD_HEIGHT_BASE; y <= surface; y++) {
        if (IsCave(world->seed, gx, y, gz, surface))
          continue;

        BlockId id;
        if (y == surface)
          id = grassId;
        else if (y > surface - dirt)
          id = dirtId;
        else
          id = stoneId;

        chunk->blocks[x][y - WORLD_HEIGHT_BASE][z] = id;
      }
    }
  }

  PlaceTrees(world->seed, chunk);
  OreGen_PlaceInChunk(world, chunk);
}

static void TerrainJob(World *world, int cx, int cz) {
  Chunk *tmp = calloc(1, sizeof(*tmp));
  if (tmp == NULL)
    return;
  tmp->chunkX = cx;
  tmp->chunkZ = cz;
  GenerateTerrainInto(world, tmp);

  bool chunkReady = false;
  WORLD_LOCK(world);
  ApplyEditsToChunk(world, tmp);
  Chunk *target = ChunkMap_Find(world, cx, cz);
  if (target != NULL && target->state == CHUNK_QUEUED) {
    memcpy(target->blocks, tmp->blocks, sizeof(target->blocks));
    /* Contents just changed wholesale: bump so version-keyed caches
       (multiblock match cache, mesh staleness checks) can't go stale. */
    target->blockVersion++;
    target->state = CHUNK_TERRAIN_READY;
    World_ReattachChunkStatesLocked(world, target);
    target->meshQueued = false;
    ChunkTickableRebuild(target);
    QueueMesh(world, target);
    const int dirs[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (int i = 0; i < 4; i++) {
      Chunk *n = ChunkMap_Find(world, cx + dirs[i][0], cz + dirs[i][1]);
      if (n != NULL && n->state != CHUNK_QUEUED) {
        QueueMesh(world, n);
      }
    }
    chunkReady = true;
  }
  WORLD_UNLOCK(world);
  if (chunkReady) {
    World_ApplyPendingFluids(world);
    World_ApplyPendingEnergy(world);
    World_ApplyPendingBlockStates(world);
  }
  free(tmp);
}

static void MeshJob(World *world, int cx, int cz) {
  const Chunk *nbGrid[3][3] = {0};
  Chunk *pinned[9];
  int pinnedCount = 0;
  uint64_t version = 0;
  uint8_t *facingSnap = NULL;
  uint16_t *faceModeSnap = NULL;

  WORLD_LOCK(world);
  Chunk *chunk = ChunkMap_Find(world, cx, cz);
  if (chunk != NULL && chunk->state != CHUNK_QUEUED && !chunk->meshing) {
    for (int dx = -1; dx <= 1; dx++) {
      for (int dz = -1; dz <= 1; dz++) {
        Chunk *n = (dx == 0 && dz == 0)
                       ? chunk
                       : ChunkMap_Find(world, cx + dx, cz + dz);
        if (n != NULL && n->state != CHUNK_QUEUED) {
          n->meshing = true;
          pinned[pinnedCount++] = n;
          nbGrid[dx + 1][dz + 1] = n;
        }
      }
    }
    version = chunk->blockVersion;
    {
      size_t per = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
      facingSnap = malloc(per);
      faceModeSnap = malloc(per * sizeof(uint16_t));
      if (facingSnap != NULL)
        memset(facingSnap, 0, per);
      if (faceModeSnap != NULL)
        memset(faceModeSnap, 0, per * sizeof(uint16_t));
      if (facingSnap != NULL && faceModeSnap != NULL && chunk->states != NULL) {
        for (int lx = 0; lx < CHUNK_SIZE; lx++)
          for (int ly = 0; ly < WORLD_HEIGHT; ly++)
            for (int lz = 0; lz < CHUNK_SIZE; lz++) {
              size_t idx = BlockStateIndex(lx, ly, lz);
              BlockState *st = chunk->states[idx];
              if (st != NULL) {
                facingSnap[idx] = (uint8_t)BlockFacing_Normalize(
                    BlockState_GetInt(st, BLOCK_FACING_KEY, 0));
                int out = BlockState_GetInt(st, BLOCK_FACE_MODE_KEY, 0);
                int off = BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0);
                uint16_t v = 0;
                for (int d = 0; d < 6; d++) {
                  if ((out >> d) & 1)
                    v |= (uint16_t)(1u << (2 * d));
                  if ((off >> d) & 1)
                    v |= (uint16_t)(2u << (2 * d));
                }
                faceModeSnap[idx] = v;
              }
            }
      }
    }
  }
  WORLD_UNLOCK(world);

  if (pinnedCount == 0) {
    WORLD_LOCK(world);
    chunk = ChunkMap_Find(world, cx, cz);
    if (chunk != NULL)
      chunk->meshQueued = false;
    WORLD_UNLOCK(world);
    return;
  }

  CompletedNode *node =
      BuildMeshData(world, chunk, nbGrid, facingSnap, faceModeSnap);
  free(facingSnap);
  free(faceModeSnap);
  if (node != NULL) {
    node->version = version;
  }

  WORLD_LOCK(world);
  for (int i = 0; i < pinnedCount; i++) {
    pinned[i]->meshing = false;
  }
  if (node != NULL) {
    PushCompleted(world->stream, node);
  }
  chunk->meshQueued = false;
  WORLD_UNLOCK(world);
}

static void StreamProcessJob(World *world, JobNode *job) {
  if (job->type == JOB_TERRAIN) {
    TerrainJob(world, job->cx, job->cz);
  } else {
    MeshJob(world, job->cx, job->cz);
  }
}

static void StreamFlush(World *world) {
  WorldStream *stream = world->stream;
  for (;;) {
    WORLD_LOCK(world);
    JobNode *job = PopJob(stream);
    WORLD_UNLOCK(world);
    if (job == NULL)
      break;
    StreamProcessJob(world, job);
    free(job);
  }
}

static void WorkerMain(void *arg) {
  World *world = arg;
  WorldStream *stream = world->stream;
  for (;;) {
    WORLD_LOCK(world);
    while (!stream->stop && stream->jobHead == NULL) {
      PlatformCondWait(&stream->cond, &stream->mutex);
    }
    if (stream->stop) {
      WORLD_UNLOCK(world);
      break;
    }
    JobNode *job = PopJob(stream);
    WORLD_UNLOCK(world);
    if (job == NULL)
      continue;
    StreamProcessJob(world, job);
    free(job);
  }
}

static void UploadCompletedMesh(World *world, Chunk *chunk,
                                CompletedNode *node) {
  bool wasLoaded = (chunk->state == CHUNK_LOADED);
  if (wasLoaded && chunk->model.meshes != NULL) {
    UnloadModel(chunk->model);
  }

  if (node->vertCount > 0) {
    Mesh mesh = {0};
    mesh.vertexCount = node->vertCount;
    mesh.triangleCount = node->vertCount / 3;
    mesh.vertices = (float *)node->vertices;
    mesh.normals = (float *)node->normals;
    mesh.colors = node->colors;
    mesh.texcoords = node->texcoords;
    UploadMesh(&mesh, false);
    chunk->model = LoadModelFromMesh(mesh);
    chunk->model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture =
        Block_GetAtlasTexture();
  } else {
    chunk->model = (Model){0};
  }
  chunk->state = CHUNK_LOADED;
  if (!wasLoaded)
    SeedChunkTicksLocked(world, chunk);
}

static void FreeCompletedNode(CompletedNode *node) {
  free(node->vertices);
  free(node->normals);
  free(node->texcoords);
  free(node->colors);
  free(node);
}

static void DrainCompleted(World *world, int budget) {
  WorldStream *stream = world->stream;
  int uploads = 0;
  for (;;) {
    if (uploads >= budget)
      break;
    WORLD_LOCK(world);
    CompletedNode *node = PopCompleted(stream);
    WORLD_UNLOCK(world);
    if (node == NULL)
      break;

    WORLD_LOCK(world);
    Chunk *chunk = ChunkMap_Find(world, node->cx, node->cz);
    if (chunk != NULL && chunk->blockVersion == node->version &&
        chunk->state != CHUNK_QUEUED) {
      UploadCompletedMesh(world, chunk, node);
      uploads++;
    } else {
      free(node->vertices);
      free(node->normals);
      free(node->texcoords);
      free(node->colors);
      if (chunk != NULL && chunk->blockVersion != node->version) {
        QueueMesh(world, chunk);
      }
    }
    WORLD_UNLOCK(world);
    free(node);
  }
}

int World_GetBlockNoLock(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return 0;
  Chunk *chunk = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (chunk == NULL || chunk->state == CHUNK_QUEUED)
    return 0;
  return chunk->blocks[LocalCoord(x)][y - WORLD_HEIGHT_BASE][LocalCoord(z)];
}

int World_GetBlock(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return 0;
  WORLD_LOCK(world);
  int out = World_GetBlockNoLock(world, x, y, z);
  WORLD_UNLOCK(world);
  return out;
}

int World_ForEachFacePlane(World *world, int x, int y, int z, BlockDir normal,
                           BlockId planeBlock, int limit, FacePlaneFn fn,
                           void *user) {
  if (world == NULL || fn == NULL || limit <= 0 || normal < 0 ||
      normal >= BLOCK_DIR_COUNT)
    return 0;
  int nx, ny, nz;
  BlockDir_Delta(normal, &nx, &ny, &nz);

  typedef struct {
    int x, y, z;
  } Cell;

  Cell *queue = malloc(sizeof(Cell) * (size_t)limit);
  Cell *visited = malloc(sizeof(Cell) * (size_t)limit);
  if (queue == NULL || visited == NULL) {
    free(queue);
    free(visited);
    return 0;
  }
  int qh = 0, qt = 0, seen = 0, done = 0;
  queue[qt++] = (Cell){x, y, z};
  visited[seen++] = queue[0];
  while (qh < qt && done < limit) {
    Cell c = queue[qh++];
    if (c.y < WORLD_HEIGHT_BASE || c.y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
      continue;
    BlockId support =
        (BlockId)World_GetBlock(world, c.x - nx, c.y - ny, c.z - nz);
    if (support != planeBlock)
      continue;
    done++;
    if (!fn(user, c.x, c.y, c.z))
      break;
    for (int d = 0; d < BLOCK_DIR_COUNT; d++) {
      int dx, dy, dz;
      BlockDir_Delta((BlockDir)d, &dx, &dy, &dz);
      if (dx * nx + dy * ny + dz * nz != 0)
        continue;
      int cx = c.x + dx, cy = c.y + dy, cz = c.z + dz;
      if (seen >= limit)
        continue;
      bool dup = false;
      for (int i = 0; i < seen && !dup; i++)
        dup = visited[i].x == cx && visited[i].y == cy && visited[i].z == cz;
      if (dup)
        continue;
      visited[seen++] = (Cell){cx, cy, cz};
      queue[qt++] = (Cell){cx, cy, cz};
    }
  }
  free(queue);
  free(visited);
  return done;
}

typedef struct {
  int nx, ny, nz;
  int sx, sy, sz;
  BlockId nid;
  BlockId srcid;
  BlockNeighborFn fn;
} NeighborNotify;

void World_SetBlock(World *world, int x, int y, int z, BlockId id) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return;
  int cx = ChunkCoord(x);
  int cz = ChunkCoord(z);
  int lx = LocalCoord(x);
  int lz = LocalCoord(z);
  int ly = y - WORLD_HEIGHT_BASE;

  NeighborNotify notes[6];
  int noteCount = 0;
  uint64_t now = world->tickTime;
  BlockState *saved = NULL;

  WORLD_LOCK(world);
  RecordEdit(world, x, y, z, id);

  Chunk *chunk = ChunkMap_Find(world, cx, cz);
  BlockId oldId = id;
  if (chunk != NULL && chunk->state != CHUNK_QUEUED) {
    oldId = chunk->blocks[lx][ly][lz];
    if (oldId != id && chunk->states != NULL) {
      size_t sidx = BlockStateIndex(lx, ly, lz);
      saved = chunk->states[sidx];
      chunk->states[sidx] = NULL;
    }
    if (oldId != id && chunk->aux != NULL)
      chunk->aux[((lx * WORLD_HEIGHT) + ly) * CHUNK_SIZE + lz] = 0;
    chunk->blocks[lx][ly][lz] = id;
    chunk->blockVersion++;
    QueueMesh(world, chunk);
    ChunkTickableUpdate(chunk, lx, ly, lz, oldId, id);
  }

  if (lx == 0) {
    Chunk *n = ChunkMap_Find(world, cx - 1, cz);
    if (n != NULL && n->state != CHUNK_QUEUED)
      QueueMesh(world, n);
  }
  if (lx == CHUNK_SIZE - 1) {
    Chunk *n = ChunkMap_Find(world, cx + 1, cz);
    if (n != NULL && n->state != CHUNK_QUEUED)
      QueueMesh(world, n);
  }
  if (lz == 0) {
    Chunk *n = ChunkMap_Find(world, cx, cz - 1);
    if (n != NULL && n->state != CHUNK_QUEUED)
      QueueMesh(world, n);
  }
  if (lz == CHUNK_SIZE - 1) {
    Chunk *n = ChunkMap_Find(world, cx, cz + 1);
    if (n != NULL && n->state != CHUNK_QUEUED)
      QueueMesh(world, n);
  }

  if (world->schedulingEnabled) {
    BlockType *bt = Block_GetType(id);
    if ((bt->tick != NULL || bt->tickDef != NULL) && bt->tickOnPlace) {
      uint32_t delay = bt->tickInterval > 0 ? bt->tickInterval : 1;
      ScheduleTickLockedPrio(world, x, y, z, id, delay, bt->tickPriority);
    }

    static const int D[6][3] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                                {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};
    for (int i = 0; i < 6; i++) {
      int nx = x + D[i][0], ny = y + D[i][1], nz = z + D[i][2];
      if (ny < WORLD_HEIGHT_BASE || ny >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
        continue;
      Chunk *nc = ChunkMap_Find(world, ChunkCoord(nx), ChunkCoord(nz));
      if (nc == NULL || nc->state == CHUNK_QUEUED)
        continue;
      int nlx = LocalCoord(nx), nlz = LocalCoord(nz);
      int nly = ny - WORLD_HEIGHT_BASE;
      BlockId nid = nc->blocks[nlx][nly][nlz];
      BlockType *nbt = Block_GetType(nid);
      if (nbt->tickOnNeighborChange &&
          (nbt->tick != NULL || nbt->tickDef != NULL))
        ScheduleTickLockedPrio(world, nx, ny, nz, nid, 1, nbt->tickPriority);
      if (nbt->onNeighborChanged != NULL) {
        notes[noteCount++] = (NeighborNotify){
            nx, ny, nz, x, y, z, nid, id, nbt->onNeighborChanged};
      }
    }
  }
  WORLD_UNLOCK(world);

  if (world->schedulingEnabled && oldId != id) {
    BlockType *oldBt = Block_GetType(oldId);
    BlockType *newBt = Block_GetType(id);
    if (oldBt->onBroken != NULL)
      oldBt->onBroken(world, x, y, z, oldId, id, saved);
    else if (saved != NULL)
      MachineOnBroken(world, x, y, z, oldId, id, saved);
    if (oldBt->onRemoved != NULL)
      oldBt->onRemoved(world, x, y, z, oldId, id);
    if (id != BLOCK_AIR) {
      World_EnsureBlockRuntimeState(world, x, y, z, id);
      if (newBt->onPlaced != NULL)
        newBt->onPlaced(world, x, y, z, id, oldId);
    }
  }
  if (saved != NULL)
    BlockStateFree(saved);

  for (int i = 0; i < noteCount; i++) {
    NeighborNotify *nt = &notes[i];
    nt->fn(world, nt->nx, nt->ny, nt->nz, nt->sx, nt->sy, nt->sz, nt->srcid,
           now);
  }
}

uint8_t World_GetTechTier(World *world) { return world ? world->techTier : 0; }

bool World_SetTechTier(World *world, uint8_t tier) {
  if (world == NULL || tier >= VOLT_COUNT)
    return false;
  world->techTier = tier;
  return true;
}

bool World_RaiseTechTier(World *world, uint8_t tier) {
  if (world == NULL || tier >= VOLT_COUNT || tier <= world->techTier)
    return false;
  world->techTier = tier;
  return true;
}

static bool HomeNameEquals(const char *a, const char *b) {
  while (*a && *b) {
    char ca = *a++;
    char cb = *b++;
    if (ca >= 'A' && ca <= 'Z')
      ca = (char)(ca - 'A' + 'a');
    if (cb >= 'A' && cb <= 'Z')
      cb = (char)(cb - 'A' + 'a');
    if (ca != cb)
      return false;
  }
  return *a == '\0' && *b == '\0';
}

bool World_SetHome(World *world, const char *name, Vector3 pos) {
  if (world == NULL || name == NULL || name[0] == '\0')
    return false;
  int count = world->homeCount;
  if (count > WORLD_HOME_SLOTS)
    count = WORLD_HOME_SLOTS;
  for (int i = 0; i < count; i++) {
    if (HomeNameEquals(world->homes[i].name, name)) {
      world->homes[i].x = pos.x;
      world->homes[i].y = pos.y;
      world->homes[i].z = pos.z;
      return true;
    }
  }
  if (count >= WORLD_HOME_SLOTS)
    return false;
  WorldHome *h = &world->homes[count];
  snprintf(h->name, sizeof(h->name), "%s", name);
  h->x = pos.x;
  h->y = pos.y;
  h->z = pos.z;
  world->homeCount = count + 1;
  return true;
}

bool World_GetHome(World *world, const char *name, Vector3 *out) {
  if (world == NULL || name == NULL || out == NULL)
    return false;
  int count = world->homeCount;
  if (count > WORLD_HOME_SLOTS)
    count = WORLD_HOME_SLOTS;
  for (int i = 0; i < count; i++) {
    if (HomeNameEquals(world->homes[i].name, name)) {
      out->x = world->homes[i].x;
      out->y = world->homes[i].y;
      out->z = world->homes[i].z;
      return true;
    }
  }
  return false;
}

static void World_InitCommon(World *world, uint64_t seed, bool syncGenerate) {
  memset(world, 0, sizeof(*world));
  world->seed = seed;
  world->worldgenVersion = WORLDGEN_VERSION;
  world->depositScale = OreGen_DefaultDepositScale();
  World_InitSaveSections();
  world->render_distance = 4;
  world->tickHz = (float)TICK_HZ;
  world->playSessionStartUs = Platform_NowMicros();
  world->capacity = 64;
  world->table = calloc((size_t)world->capacity, sizeof(Chunk *));
  world->drawCap = 0;
  world->drawList = NULL;
  world->edits = NULL;
  world->editCount = 0;
  world->editCap = 0;
  world->hasPlayerChunk = false;

  WorldStream *stream = calloc(1, sizeof(*stream));
  world->stream = stream;
  PlatformMutexInit(&stream->mutex);
  PlatformCondInit(&stream->cond);
  stream->syncFallback = true;
  world->schedulingEnabled = true;

  if (syncGenerate) {
    for (int cx = -2; cx <= 2; cx++) {
      for (int cz = -2; cz <= 2; cz++) {
        EnqueueIfMissing(world, cx, cz);
      }
    }

    StreamFlush(world);
    DrainCompleted(world, INT_MAX);
  }
  stream->syncFallback = false;

  if (PlatformThreadCreate(&stream->thread, WorkerMain, world)) {
    stream->threadStarted = true;
  } else {
    stream->syncFallback = true;
  }
}

double World_RealPlaySeconds(const World *world) {
  if (world == NULL)
    return 0.0;
  uint64_t now = Platform_NowMicros();
  double session = now > world->playSessionStartUs
                       ? (double)(now - world->playSessionStartUs) / 1000000.0
                       : 0.0;
  return world->playSeconds + session;
}

void World_Init(World *world, uint64_t seed) {
  World_InitCommon(world, seed, true);
}

void World_InitDeferred(World *world, uint64_t seed) {
  World_InitCommon(world, seed, false);
}

void World_Update(World *world, Vector3 playerPos) {
  int pcx = ChunkCoord((int)floorf(playerPos.x));
  int pcz = ChunkCoord((int)floorf(playerPos.z));

  if (!world->hasPlayerChunk || pcx != world->lastPlayerCX ||
      pcz != world->lastPlayerCZ) {
    RescanAround(world, pcx, pcz);
    world->lastPlayerCX = pcx;
    world->lastPlayerCZ = pcz;
    world->hasPlayerChunk = true;
  }

  if (world->stream->syncFallback) {
    StreamFlush(world);
  }

  DrainCompleted(world, 3);
  WORLD_LOCK(world);
  PruneFarChunksLocked(world, pcx, pcz);
  WORLD_UNLOCK(world);
  World_ApplyPendingFluids(world);
  World_ApplyPendingEnergy(world);
  World_ApplyPendingBlockStates(world);
  World_AdvanceTicks(world, GetFrameTime());
}

void World_Draw(World *world, Camera3D camera, Shader shader) {
  WORLD_LOCK(world);
  if (world->drawCap < world->capacity) {
    Chunk **drawList =
        realloc(world->drawList, (size_t)world->capacity * sizeof(Chunk *));
    if (drawList != NULL) {
      world->drawList = drawList;
      world->drawCap = world->capacity;
    }
  }
  int visibleCount = 0;
  int drawCap = world->drawCap;
  if (world->drawList != NULL) {
    for (int i = 0; i < world->capacity && visibleCount < drawCap; i++) {
      Chunk *c = world->table[i];
      if (c != NULL && c->state == CHUNK_LOADED && c->model.meshes != NULL) {
        world->drawList[visibleCount++] = c;
      }
    }
  }
  WORLD_UNLOCK(world);

  Vector3 forward =
      Vector3Normalize(Vector3Subtract(camera.target, camera.position));
  Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, camera.up));
  Vector3 up = Vector3CrossProduct(right, forward);

  float aspect = (float)GetScreenWidth() / (float)GetScreenHeight();
  float tanV = tanf(DEG2RAD * camera.fovy * 0.5f);
  float tanH = tanV * aspect;

  Vector3 planes[5];
  planes[0] = Vector3Normalize(Vector3CrossProduct(
      Vector3Subtract(forward, Vector3Scale(right, tanH)), up));
  planes[1] = Vector3Normalize(
      Vector3CrossProduct(up, Vector3Add(forward, Vector3Scale(right, tanH))));
  planes[2] = Vector3Normalize(
      Vector3CrossProduct(Vector3Add(forward, Vector3Scale(up, tanV)), right));
  planes[3] = Vector3Normalize(Vector3CrossProduct(
      right, Vector3Subtract(forward, Vector3Scale(up, tanV))));
  planes[4] = forward;

  float radius =
      sqrtf(CHUNK_SIZE * CHUNK_SIZE * 2 + WORLD_HEIGHT * WORLD_HEIGHT) * 0.5f;

  for (int i = 0; i < visibleCount; i++) {
    Chunk *chunk = world->drawList[i];
    Vector3 center = {chunk->chunkX * CHUNK_SIZE + CHUNK_SIZE * 0.5f,
                      (float)(WORLD_HEIGHT_BASE + WORLD_HEIGHT / 2),
                      chunk->chunkZ * CHUNK_SIZE + CHUNK_SIZE * 0.5f};

    bool visible = true;
    for (int p = 0; p < 5; p++) {
      if (Vector3DotProduct(
              planes[p], Vector3Subtract(center, camera.position)) < -radius) {
        visible = false;
        break;
      }
    }

    if (visible) {
      if (shader.id != 0) {
        for (int m = 0; m < chunk->model.materialCount; m++)
          chunk->model.materials[m].shader = shader;
      }
      DrawModel(chunk->model, (Vector3){0, 0, 0}, 1.0f, WHITE);
    }
  }
}

int World_BlockBoxes(World *world, int x, int y, int z, BlockBox *out,
                     int max) {
  if (out == NULL || max <= 0)
    return 0;
  BlockId cell = (BlockId)World_GetBlock(world, x, y, z);
  if (cell == 0)
    return 0;
  BlockType *bt = Block_GetType(cell);
  float size = Block_TypeBoxSize(bt);
  float lo = (1.0f - size) * 0.5f;
  float bmin[3] = {(float)x + lo, (float)y + lo, (float)z + lo};
  float bmax[3] = {bmin[0] + size, bmin[1] + size, bmin[2] + size};
  out[0].min = (Vector3){bmin[0], bmin[1], bmin[2]};
  out[0].max = (Vector3){bmax[0], bmax[1], bmax[2]};
  int n = 1;
  if (bt == NULL || bt->shape != BLOCK_SHAPE_CONNECTABLE)
    return n;
  BlockState *st = World_GetBlockState(world, x, y, z);
  int off = st != NULL ? BlockState_GetInt(st, BLOCK_FACE_OFF_KEY, 0) : 0;
  for (int f = 0; f < 6 && n < max; f++) {
    if (off & (1 << f))
      continue;
    int dx, dy, dz;
    BlockDir_Delta((BlockDir)f, &dx, &dy, &dz);
    BlockId nid = (BlockId)World_GetBlock(world, x + dx, y + dy, z + dz);
    if (!Block_ConnectsTo(cell, nid))
      continue;
    float amin[3] = {bmin[0], bmin[1], bmin[2]};
    float amax[3] = {bmax[0], bmax[1], bmax[2]};
    int a = dx != 0 ? 0 : dy != 0 ? 1 : 2;
    int delta = a == 0 ? dx : a == 1 ? dy : dz;
    float cellMin = a == 0 ? (float)x : a == 1 ? (float)y : (float)z;
    if (delta > 0) {
      amin[a] = bmax[a];
      amax[a] = cellMin + 1.0f;
    } else {
      amin[a] = cellMin;
      amax[a] = bmin[a];
    }
    out[n].min = (Vector3){amin[0], amin[1], amin[2]};
    out[n].max = (Vector3){amax[0], amax[1], amax[2]};
    n++;
  }
  return n;
}

static bool RayBoxHit(const float o[3], const float d[3], const float bmin[3],
                      const float bmax[3], int *outAxis, float *outSign) {
  float tNear = -INFINITY, tFar = INFINITY;
  int hitAxis = -1;
  float hitSign = 0.0f;
  for (int a = 0; a < 3; a++) {
    if (fabsf(d[a]) < 1e-8f) {
      if (o[a] < bmin[a] || o[a] > bmax[a])
        return false;
      continue;
    }
    float inv = 1.0f / d[a];
    float t1 = (bmin[a] - o[a]) * inv;
    float t2 = (bmax[a] - o[a]) * inv;
    float sign = -1.0f;
    if (t1 > t2) {
      float t = t1;
      t1 = t2;
      t2 = t;
      sign = 1.0f;
    }
    if (t1 > tNear) {
      tNear = t1;
      hitAxis = a;
      hitSign = sign;
    }
    if (t2 < tFar)
      tFar = t2;
    if (tNear > tFar)
      return false;
  }
  if (tFar < 0.0f)
    return false;
  if (outAxis != NULL)
    *outAxis = hitAxis;
  if (outSign != NULL)
    *outSign = hitSign;
  return true;
}

int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outBlock,
                  Vector3 *outNormal) {
  int x = (int)floorf(origin.x);
  int y = (int)floorf(origin.y);
  int z = (int)floorf(origin.z);

  float stepX = (dir.x > 0) ? 1 : -1;
  float stepY = (dir.y > 0) ? 1 : -1;
  float stepZ = (dir.z > 0) ? 1 : -1;

  float tDeltaX = (dir.x == 0) ? INFINITY : fabsf(1.0f / dir.x);
  float tDeltaY = (dir.y == 0) ? INFINITY : fabsf(1.0f / dir.y);
  float tDeltaZ = (dir.z == 0) ? INFINITY : fabsf(1.0f / dir.z);

  float tMaxX = (dir.x > 0) ? ((x + 1.0f - origin.x) * tDeltaX)
                            : ((origin.x - x) * tDeltaX);
  float tMaxY = (dir.y > 0) ? ((y + 1.0f - origin.y) * tDeltaY)
                            : ((origin.y - y) * tDeltaY);
  float tMaxZ = (dir.z > 0) ? ((z + 1.0f - origin.z) * tDeltaZ)
                            : ((origin.z - z) * tDeltaZ);

  float o[3] = {origin.x, origin.y, origin.z};
  float d[3] = {dir.x, dir.y, dir.z};

  for (int i = 0; i < 30; i++) {
    BlockId cell = (BlockId)World_GetBlock(world, x, y, z);
    if (cell != 0) {
      BlockBox boxes[7];
      int boxCount = World_BlockBoxes(world, x, y, z, boxes, 7);
      int axis = -1;
      float sign = 0.0f;
      bool hit = false;
      for (int bi = 0; bi < boxCount && !hit; bi++) {
        float bmin[3] = {boxes[bi].min.x, boxes[bi].min.y, boxes[bi].min.z};
        float bmax[3] = {boxes[bi].max.x, boxes[bi].max.y, boxes[bi].max.z};
        hit = RayBoxHit(o, d, bmin, bmax, &axis, &sign);
      }
      if (hit) {
        *outBlock = (Vector3){(float)x, (float)y, (float)z};
        *outNormal = axis == 0   ? (Vector3){sign, 0.0f, 0.0f}
                     : axis == 1 ? (Vector3){0.0f, sign, 0.0f}
                                 : (Vector3){0.0f, 0.0f, sign};
        return 1;
      }
    }

    if (tMaxX < tMaxY) {
      if (tMaxX < tMaxZ) {
        x += (int)stepX;
        tMaxX += tDeltaX;
      } else {
        z += (int)stepZ;
        tMaxZ += tDeltaZ;
      }
    } else {
      if (tMaxY < tMaxZ) {
        y += (int)stepY;
        tMaxY += tDeltaY;
      } else {
        z += (int)stepZ;
        tMaxZ += tDeltaZ;
      }
    }
  }
  return 0;
}

void World_Unload(World *world) {
  free(world->questProgress);
  world->questProgress = NULL;
  world->questProgressCount = 0;
  world->questProgressCap = 0;
  free(world->mbCacheHits);
  world->mbCacheHits = NULL;
  WorldStream *stream = world->stream;
  if (stream == NULL)
    return;

  WORLD_LOCK(world);
  stream->stop = true;
  PlatformCondSignal(&stream->cond);
  WORLD_UNLOCK(world);

  if (stream->threadStarted) {
    PlatformThreadJoin(stream->thread);
  }

  WORLD_LOCK(world);
  for (;;) {
    JobNode *job = PopJob(stream);
    if (job == NULL)
      break;
    free(job);
  }
  for (;;) {
    CompletedNode *node = PopCompleted(stream);
    if (node == NULL)
      break;
    FreeCompletedNode(node);
  }
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL)
      continue;
    if (c->state == CHUNK_LOADED && c->model.meshes != NULL) {
      UnloadModel(c->model);
    }
    free(c->tickables);
    free(c->tint);
    free(c->aux);
    if (c->states != NULL) {
      size_t n = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
      for (size_t k = 0; k < n; k++)
        BlockStateFree(c->states[k]);
      free(c->states);
    }
    free(c);
  }
  for (int i = 0; i < world->pendingBlockStateCount; i++) {
    free(world->pendingBlockStates[i].slots);
    free(world->pendingBlockStates[i].kv);
  }
  free(world->pendingBlockStates);
  for (int i = 0; i < world->pendingFluidCount; i++)
    free(world->pendingFluids[i].fluids);
  for (int i = 0; i < world->pendingEnergyCount; i++)
    free(world->pendingEnergy[i].energy);
  World_DetachedStatesFreeLocked(world);
  free(world->table);
  free(world->drawList);
  free(world->edits);
  EditIndex_Free(world->editIndex);
  free(world->randomSnap);
  free(world->ticks);
  free(world->tickDue);
  free(world->tickSet);
  free(world->tickSetOcc);
  free(world->oreRegrows);
  free(world->pendingFluids);
  free(world->pendingEnergy);
  WORLD_UNLOCK(world);

  PlatformMutexDestroy(&stream->mutex);
  PlatformCondDestroy(&stream->cond);
  free(stream);

  world->table = NULL;
  world->capacity = 0;
  world->count = 0;
  world->drawList = NULL;
  world->drawCap = 0;
  world->edits = NULL;
  world->editCount = 0;
  world->editCap = 0;
  world->editIndex = NULL;
  world->randomSnap = NULL;
  world->randomSnapCap = 0;
  world->stateChanges = 0;
  world->stream = NULL;
  world->ticks = NULL;
  world->tickCount = 0;
  world->tickCap = 0;
  world->tickSet = NULL;
  world->tickSetOcc = NULL;
  world->tickSetCap = 0;
  world->postTickFn = NULL;
  world->postTickCtx = NULL;
  world->tickAccum = 0.0f;
  world->tickTime = 0;
  world->tickOrder = 0;
  world->schedulingEnabled = false;

  Block_UnloadRegistry();
}
