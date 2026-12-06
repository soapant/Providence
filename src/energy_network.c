#include "world_internal.h"
#include "capability.h"

typedef struct {
  int32_t x, y, z;
  int value;
  bool used;
} PosEntry;

typedef struct {
  PosEntry *entries;
  int cap;
  int count;
} PosMap;

typedef struct {
  int32_t x, y, z;
} Pos3;

static uint64_t PosHash(int32_t x, int32_t y, int32_t z) {
  uint64_t h = (uint64_t)(uint32_t)x * 0x9E3779B185EBCA6DULL;
  h ^= (uint64_t)(uint32_t)y * 0xC2B2AE3D27D4EB4FULL;
  h ^= (uint64_t)(uint32_t)z * 0x165667B19E3779F9ULL;
  h ^= h >> 29;
  h *= 0xBF58476D1CE4E5B9ULL;
  h ^= h >> 32;
  return h;
}

static void PosMapInit(PosMap *m) {
  m->cap = 64;
  m->count = 0;
  m->entries = calloc((size_t)m->cap, sizeof(PosEntry));
}

static void PosMapGrow(PosMap *m) {
  int newCap = m->cap * 2;
  PosEntry *next = calloc((size_t)newCap, sizeof(PosEntry));
  uint32_t mask = (uint32_t)newCap - 1;
  for (int i = 0; i < m->cap; i++) {
    if (!m->entries[i].used)
      continue;
    uint32_t idx =
        (uint32_t)PosHash(m->entries[i].x, m->entries[i].y, m->entries[i].z) &
        mask;
    while (next[idx].used)
      idx = (idx + 1) & mask;
    next[idx] = m->entries[i];
  }
  free(m->entries);
  m->entries = next;
  m->cap = newCap;
}

static bool PosMapGet(PosMap *m, int32_t x, int32_t y, int32_t z, int *out) {
  if (m->entries == NULL)
    return false;
  uint32_t mask = (uint32_t)m->cap - 1;
  uint32_t idx = (uint32_t)PosHash(x, y, z) & mask;
  for (;;) {
    PosEntry *e = &m->entries[idx];
    if (!e->used)
      return false;
    if (e->x == x && e->y == y && e->z == z) {
      if (out != NULL)
        *out = e->value;
      return true;
    }
    idx = (idx + 1) & mask;
  }
}

static void PosMapPut(PosMap *m, int32_t x, int32_t y, int32_t z, int value) {
  if ((m->count + 1) * 10 >= m->cap * 7)
    PosMapGrow(m);
  uint32_t mask = (uint32_t)m->cap - 1;
  uint32_t idx = (uint32_t)PosHash(x, y, z) & mask;
  for (;;) {
    PosEntry *e = &m->entries[idx];
    if (!e->used) {
      e->used = true;
      e->x = x;
      e->y = y;
      e->z = z;
      e->value = value;
      m->count++;
      return;
    }
    if (e->x == x && e->y == y && e->z == z) {
      e->value = value;
      return;
    }
    idx = (idx + 1) & mask;
  }
}

static bool EnergyKindForId(BlockId id, bool *isConnectable) {
  if (id == BLOCK_AIR)
    return false;
  BlockType *bt = Block_GetType(id);
  if (Block_IsConnectable(id)) {
    if ((Block_GetConnectKindMask(id) & CONNECT_KIND_MASK(CAP_ENERGY)) == 0)
      return false;
    if (isConnectable != NULL)
      *isConnectable = true;
    return true;
  }
  if (isConnectable != NULL)
    *isConnectable = false;
  if (bt->energyPortCount > 0)
    return true;
  if (bt->machine != NULL) {
    const MachineDef *m = Machine_Find(bt->machine);
    if (m != NULL && m->energyStorageCount > 0)
      return true;
  }
  return false;
}

bool Energy_IsNodeBlock(BlockId id) { return EnergyKindForId(id, NULL); }

static BlockId EnergyBlockAtLocked(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return BLOCK_AIR;
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c == NULL || c->state == CHUNK_QUEUED)
    return BLOCK_AIR;
  return c->blocks[LocalCoord(x)][y - WORLD_HEIGHT_BASE][LocalCoord(z)];
}

static BlockId EnergyNodeKindLocked(World *world, int x, int y, int z,
                                    bool *isConnectable) {
  BlockId id = EnergyBlockAtLocked(world, x, y, z);
  if (!EnergyKindForId(id, isConnectable))
    return BLOCK_AIR;
  return id;
}

void World_EnergyRebuildAt(World *world, int x, int y, int z) {
  if (world == NULL)
    return;
  static const int dirs[6][3] = {{1, 0, 0},  {-1, 0, 0}, {0, 1, 0},
                                 {0, -1, 0}, {0, 0, 1},  {0, 0, -1}};

  WORLD_LOCK(world);

  int *affected = NULL;
  int netCount = (int)arrlen(world->energyNetworks);
  for (int ni = 0; ni < netCount; ni++) {
    EnergyNetwork *net = &world->energyNetworks[ni];
    bool hit = false;
    for (int i = 0; i < arrlen(net->nodes) && !hit; i++) {
      EnergyNode *nd = &net->nodes[i];
      int dist = abs(nd->x - x) + abs(nd->y - y) + abs(nd->z - z);
      if (dist <= 1)
        hit = true;
    }
    if (hit)
      arrpush(affected, ni);
  }
  if (arrlen(affected) > 0) {
    EnergyNetwork *kept = NULL;
    for (int ni = 0; ni < netCount; ni++) {
      bool skip = false;
      for (int ai = 0; ai < arrlen(affected); ai++)
        if (affected[ai] == ni)
          skip = true;
      if (skip)
        arrfree(world->energyNetworks[ni].nodes);
      else
        arrpush(kept, world->energyNetworks[ni]);
    }
    arrfree(world->energyNetworks);
    world->energyNetworks = kept;
  }
  arrfree(affected);

  PosMap visited;
  PosMapInit(&visited);

  Pos3 *seeds = NULL;
  if (EnergyNodeKindLocked(world, x, y, z, NULL) != BLOCK_AIR) {
    arrpush(seeds, ((Pos3){x, y, z}));
  } else {
    for (int d = 0; d < 6; d++) {
      int nx = x + dirs[d][0], ny = y + dirs[d][1], nz = z + dirs[d][2];
      if (EnergyNodeKindLocked(world, nx, ny, nz, NULL) != BLOCK_AIR)
        arrpush(seeds, ((Pos3){nx, ny, nz}));
    }
  }

  for (int si = 0; si < arrlen(seeds); si++) {
    Pos3 seed = seeds[si];
    int dummy = 0;
    if (PosMapGet(&visited, seed.x, seed.y, seed.z, &dummy))
      continue;
    int netIdx = (int)arrlen(world->energyNetworks);
    EnergyNetwork empty = {0};
    arrpush(world->energyNetworks, empty);
    Pos3 *stack = NULL;
    arrpush(stack, seed);
    PosMapPut(&visited, seed.x, seed.y, seed.z, netIdx);
    while (arrlen(stack) > 0) {
      Pos3 cur = arrpop(stack);
      bool isConnectable = false;
      BlockId bid = EnergyNodeKindLocked(world, cur.x, cur.y, cur.z, &isConnectable);
      if (bid == BLOCK_AIR)
        continue;
      EnergyNode node = {cur.x, cur.y, cur.z, bid, isConnectable};
      arrpush(world->energyNetworks[netIdx].nodes, node);
      for (int d = 0; d < 6; d++) {
        int nx = cur.x + dirs[d][0], ny = cur.y + dirs[d][1],
            nz = cur.z + dirs[d][2];
        int seen = 0;
        if (PosMapGet(&visited, nx, ny, nz, &seen))
          continue;
        if (EnergyNodeKindLocked(world, nx, ny, nz, NULL) == BLOCK_AIR)
          continue;
        PosMapPut(&visited, nx, ny, nz, netIdx);
        arrpush(stack, ((Pos3){nx, ny, nz}));
      }
    }
    arrfree(stack);
  }

  arrfree(seeds);
  free(visited.entries);
  WORLD_UNLOCK(world);
}

int World_EnergyNetworkCount(World *world) {
  if (world == NULL)
    return 0;
  WORLD_LOCK(world);
  int n = (int)arrlen(world->energyNetworks);
  WORLD_UNLOCK(world);
  return n;
}

int World_EnergyNetworkAt(World *world, int x, int y, int z) {
  if (world == NULL)
    return -1;
  WORLD_LOCK(world);
  int found = -1;
  int netCount = (int)arrlen(world->energyNetworks);
  for (int ni = 0; ni < netCount && found < 0; ni++) {
    EnergyNetwork *net = &world->energyNetworks[ni];
    for (int i = 0; i < arrlen(net->nodes); i++) {
      if (net->nodes[i].x == x && net->nodes[i].y == y &&
          net->nodes[i].z == z) {
        found = ni;
        break;
      }
    }
  }
  WORLD_UNLOCK(world);
  return found;
}

const EnergyNode *World_EnergyNetworkNodes(World *world, int index,
                                           int *outCount) {
  if (outCount != NULL)
    *outCount = 0;
  if (world == NULL)
    return NULL;
  WORLD_LOCK(world);
  const EnergyNode *nodes = NULL;
  if (index >= 0 && index < arrlen(world->energyNetworks)) {
    nodes = world->energyNetworks[index].nodes;
    if (outCount != NULL)
      *outCount = (int)arrlen(nodes);
  }
  WORLD_UNLOCK(world);
  return nodes;
}
