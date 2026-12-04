#include "world.h"
#include "recipes.h"
#include "capability.h"
#include "platform.h"
#include "deps/raymath.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <limits.h>
#include <stdio.h>

#define JOB_TERRAIN 0
#define JOB_MESH 1

typedef struct JobNode {
  int type;
  int cx;
  int cz;
  struct JobNode *next;
} JobNode;

typedef struct CompletedNode {
  int cx;
  int cz;
  Vector3 *vertices;
  Vector3 *normals;
  float *texcoords;
  unsigned char *colors;
  int vertCount;
  uint64_t version;
  struct CompletedNode *next;
} CompletedNode;

typedef struct WorldStream {
  JobNode *jobHead;
  JobNode *jobTail;
  CompletedNode *doneHead;
  CompletedNode *doneTail;
  PlatformMutex mutex;
  PlatformCond cond;
  PlatformThread thread;
  bool stop;
  bool syncFallback;
  bool threadStarted;
} WorldStream;

static int ChunkCoord(int v) {
  return v >= 0 ? v / CHUNK_SIZE : -((-v + CHUNK_SIZE - 1) / CHUNK_SIZE);
}

static int LocalCoord(int v) {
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

static Chunk *ChunkMap_Find(const World *world, int cx, int cz) {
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

static int ChunkMap_FindIndex(const World *world, int cx, int cz) {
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

static void ChunkMap_Grow(World *world) {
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

static void ChunkMap_Insert(World *world, Chunk *chunk) {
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

static void ChunkMap_RemoveAt(World *world, int idx) {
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

static uint32_t NoiseHash(int x, int y, int z) {
  uint32_t h = (uint32_t)(x * 374761393u) ^ (uint32_t)(y * 668265263u) ^
               (uint32_t)(z * 1440662683u);
  h = (h ^ (h >> 13)) * 1274126177u;
  return h ^ (h >> 16);
}

static float Hash01(int x, int y, int z) {
  return (float)(NoiseHash(x, y, z) & 0xFFFFFF) / 16777215.0f;
}

static float Smooth(float t) { return t * t * (3.0f - 2.0f * t); }

static float ValueNoise2(float x, float z) {
  int ix = (int)floorf(x), iz = (int)floorf(z);
  float fx = x - (float)ix, fz = z - (float)iz;
  float a = Hash01(ix, 0, iz);
  float b = Hash01(ix + 1, 0, iz);
  float c = Hash01(ix, 0, iz + 1);
  float d = Hash01(ix + 1, 0, iz + 1);
  float sx = Smooth(fx), sz = Smooth(fz);
  float v = a + (b - a) * sx;
  float w = c + (d - c) * sx;
  return v + (w - v) * sz;
}

static float ValueNoise3(float x, float y, float z) {
  int ix = (int)floorf(x), iy = (int)floorf(y), iz = (int)floorf(z);
  float fx = x - (float)ix, fy = y - (float)iy, fz = z - (float)iz;
  float sx = Smooth(fx), sy = Smooth(fy), sz = Smooth(fz);

  float a = Hash01(ix, iy, iz), b = Hash01(ix + 1, iy, iz);
  float c = Hash01(ix, iy, iz + 1), d = Hash01(ix + 1, iy, iz + 1);
  float e = Hash01(ix, iy + 1, iz), f = Hash01(ix + 1, iy + 1, iz);
  float g = Hash01(ix, iy + 1, iz + 1), h = Hash01(ix + 1, iy + 1, iz + 1);

  float v00 = a + (b - a) * sx;
  float v01 = c + (d - c) * sx;
  float v10 = e + (f - e) * sx;
  float v11 = g + (h - g) * sx;

  float w0 = v00 + (v01 - v00) * sz;
  float w1 = v10 + (v11 - v10) * sz;
  return w0 + (w1 - w0) * sy;
}

static int SurfaceHeight(int x, int z) {
  float n =
      ValueNoise2((float)x * 0.06f, (float)z * 0.06f) * 0.8f +
      ValueNoise2((float)x * 0.18f + 31.7f, (float)z * 0.18f + 31.7f) * 0.2f;
  float h = (n - 0.5f) * 10.0f;
  return (int)floorf(h);
}

static int DirtDepth(int x, int z) {
  return 3 + (int)(Hash01(x, 7777, z) * 3.0f);
}

static bool IsCave(int x, int y, int z, int surface) {
  float fx = (float)x * 0.08f + 500.0f;
  float fy = (float)y * 0.12f + 500.0f;
  float fz = (float)z * 0.08f + 500.0f;
  float a = ValueNoise3(fx, fy, fz);
  float b = ValueNoise3(fx + 137.0f, fy + 91.0f, fz + 53.0f);
  float t = (y >= surface - 2) ? 0.60f : 0.66f;
  return a > t && b > t;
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

static void QueueMesh(World *world, Chunk *chunk) {
  if (chunk->meshQueued)
    return;
  chunk->meshQueued = true;
  QueueJob(world->stream, JOB_MESH, chunk->chunkX, chunk->chunkZ);
}

#define WORLD_LOCK(w) PlatformMutexLock(&(w)->stream->mutex)
#define WORLD_UNLOCK(w) PlatformMutexUnlock(&(w)->stream->mutex)

static void ScheduleTickLocked(World *world, int x, int y, int z, BlockId type,
                               uint32_t delay);
static void TickRemoveChunkLocked(World *world, int cx, int cz);
static void SeedChunkTicksLocked(World *world, Chunk *chunk);
static void ChunkTickableRebuild(Chunk *c);
static void World_ClearBlockStateLocked(Chunk *c, int lx, int ly, int lz);
static void BlockStateFree(BlockState *st);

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
  chunk->tint = malloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE);
  if (chunk->tint != NULL)
    memset(chunk->tint, 255, (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE);
  chunk->aux =
      calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE, sizeof(uint16_t));
  chunk->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE,
                         sizeof(BlockState *));
  ChunkMap_Insert(world, chunk);
  QueueJob(world->stream, JOB_TERRAIN, cx, cz);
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

  Chunk **farChunks = malloc(sizeof(Chunk *) *
                       (size_t)(world->capacity > 0 ? world->capacity : 1));
  int farCount = 0;
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL)
      continue;
    if (ChebyshevDistance(c->chunkX, c->chunkZ, pcx, pcz) > rd + 1) {
      farChunks[farCount++] = c;
    }
  }
  for (int i = 0; i < farCount; i++) {
    Chunk *c = farChunks[i];
    if (c->meshing)
      continue;
    int idx = ChunkMap_FindIndex(world, c->chunkX, c->chunkZ);
    ChunkMap_RemoveAt(world, idx);
    TickRemoveChunkLocked(world, c->chunkX, c->chunkZ);
    if (c->state == CHUNK_LOADED && c->model.meshes != NULL) {
      UnloadModel(c->model);
    }
    free(c->tickables);
    free(c->tint);
    free(c->aux);
    if (c->states != NULL) {
      size_t n = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
      for (size_t i = 0; i < n; i++)
        BlockStateFree(c->states[i]);
      free(c->states);
    }
    free(c);
  }
  free(farChunks);
  WORLD_UNLOCK(world);
}

static const char SAVE_MAGIC[8] = {'R', 'V', 'G', 'W', 'S', 'A', 'V', 'E'};
#define SAVE_VERSION 10
#define SAVE_SECTION_BLOCK_FLUIDS 1
#define SAVE_SECTION_BLOCK_ENERGY 2

typedef struct SaveSectionDef {
  uint32_t type;
  WorldSaveSectionWriteFn write;
  WorldSaveSectionReadFn read;
  void *ud;
} SaveSectionDef;

#define MAX_SAVE_SECTIONS 16
static SaveSectionDef gSaveSections[MAX_SAVE_SECTIONS];
static int gSaveSectionCount = 0;

static bool SaveWriteBlockFluids(World *world, uint32_t *type, uint32_t *len, unsigned char **data, void *ud) {
  (void)ud;
  *type = SAVE_SECTION_BLOCK_FLUIDS; *len = 0; *data = NULL;
  uint32_t fluidStateCount = 0;
  size_t perChunk = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i];
    if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) if (c->states[k] && c->states[k]->fluidCount>0) fluidStateCount++;
  }
  if (fluidStateCount == 0) return true;
  uint32_t slen = 4 + fluidStateCount * (4+4+4+4 + (uint32_t)BLOCK_FLUID_TANKS_MAX*(2+4+4));
  unsigned char *buf = (unsigned char*)malloc(slen);
  if (!buf) return false;
  unsigned char *p=buf;
  memcpy(p,&fluidStateCount,4); p+=4;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i];
    if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) {
      BlockState *st=c->states[k];
      if (!st || st->fluidCount<=0) continue;
      int lx=(int)(k/((size_t)WORLD_HEIGHT*CHUNK_SIZE));
      int ly=(int)((k/CHUNK_SIZE)%WORLD_HEIGHT);
      int lz=(int)(k%CHUNK_SIZE);
      int32_t x=c->chunkX*CHUNK_SIZE+lx;
      int32_t y=ly+WORLD_HEIGHT_BASE;
      int32_t z=c->chunkZ*CHUNK_SIZE+lz;
      int32_t fc=st->fluidCount;
      memcpy(p,&x,4); p+=4; memcpy(p,&y,4); p+=4; memcpy(p,&z,4); p+=4; memcpy(p,&fc,4); p+=4;
      for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) {
        uint16_t fid=st->fluids[t].id; uint32_t amt=st->fluids[t].amount, cap=st->fluids[t].capacity;
        memcpy(p,&fid,2); p+=2; memcpy(p,&amt,4); p+=4; memcpy(p,&cap,4); p+=4;
      }
    }
  }
  *data=buf; *len=slen; return true;
}

static bool SaveReadBlockFluids(World *world, const unsigned char *data, uint32_t len, void *ud) {
  (void)ud;
  if (len < 4) return false;
  const unsigned char *sp=data, *se=data+len;
  uint32_t fsc=0; memcpy(&fsc,sp,4); sp+=4;
  for (uint32_t fi=0; fi<fsc; fi++) {
    if ((size_t)(se-sp) < 16 + (size_t)BLOCK_FLUID_TANKS_MAX*10) return false;
    int32_t x,y,z,fc; memcpy(&x,sp,4);sp+=4; memcpy(&y,sp,4);sp+=4; memcpy(&z,sp,4);sp+=4; memcpy(&fc,sp,4);sp+=4;
    BlockState *fst = World_EnsureBlockState(world,x,y,z);
    if (fst) {
      fst->fluidCount = fc < BLOCK_FLUID_TANKS_MAX ? fc : BLOCK_FLUID_TANKS_MAX;
      for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) {
        memcpy(&fst->fluids[t].id,sp,2); sp+=2;
        memcpy(&fst->fluids[t].amount,sp,4); sp+=4;
        memcpy(&fst->fluids[t].capacity,sp,4); sp+=4;
      }
    } else {
      if (world->pendingFluidCount == world->pendingFluidCap) {
        int nc = world->pendingFluidCap == 0 ? 16 : world->pendingFluidCap * 2;
        PendingFluidState *np = realloc(world->pendingFluids, (size_t)nc * sizeof(PendingFluidState));
        if (np) { world->pendingFluids = np; world->pendingFluidCap = nc; }
      }
      if (world->pendingFluidCount < world->pendingFluidCap) {
        PendingFluidState *ps = &world->pendingFluids[world->pendingFluidCount++];
        ps->x=x; ps->y=y; ps->z=z; ps->fluidCount = (int16_t)(fc < BLOCK_FLUID_TANKS_MAX ? fc : BLOCK_FLUID_TANKS_MAX);
        for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) {
          memcpy(&ps->fluids[t].id,sp,2); sp+=2;
          memcpy(&ps->fluids[t].amount,sp,4); sp+=4;
          memcpy(&ps->fluids[t].capacity,sp,4); sp+=4;
        }
      } else {
        sp += (size_t)BLOCK_FLUID_TANKS_MAX*10;
      }
    }
  }
  return true;
}

static bool SaveWriteBlockEnergy(World *world, uint32_t *type, uint32_t *len, unsigned char **data, void *ud) {
  (void)ud;
  *type = SAVE_SECTION_BLOCK_ENERGY; *len = 0; *data = NULL;
  uint32_t esc = 0;
  size_t perChunk = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i]; if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) if (c->states[k] && c->states[k]->energyCount>0) esc++;
  }
  if (esc == 0) return true;
  uint32_t slen = 4 + esc * (4+4+4+4 + (uint32_t)BLOCK_ENERGY_STORAGES_MAX*(8+8+8+8));
  unsigned char *buf = (unsigned char*)malloc(slen);
  if (!buf) return false;
  unsigned char *p=buf;
  memcpy(p,&esc,4); p+=4;
  for (int i=0;i<world->capacity;i++) {
    Chunk *c=world->table[i]; if (!c || !c->states) continue;
    for (size_t k=0;k<perChunk;k++) {
      BlockState *st=c->states[k];
      if (!st || st->energyCount<=0) continue;
      int lx=(int)(k/((size_t)WORLD_HEIGHT*CHUNK_SIZE));
      int ly=(int)((k/CHUNK_SIZE)%WORLD_HEIGHT);
      int lz=(int)(k%CHUNK_SIZE);
      int32_t x=c->chunkX*CHUNK_SIZE+lx, y=ly+WORLD_HEIGHT_BASE, z=c->chunkZ*CHUNK_SIZE+lz, ec=st->energyCount;
      memcpy(p,&x,4);p+=4; memcpy(p,&y,4);p+=4; memcpy(p,&z,4);p+=4; memcpy(p,&ec,4);p+=4;
      for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) {
        uint64_t amt=st->energy[t].amount, cap=st->energy[t].capacity, mr=st->energy[t].maxReceive, me=st->energy[t].maxExtract;
        memcpy(p,&amt,8);p+=8; memcpy(p,&cap,8);p+=8; memcpy(p,&mr,8);p+=8; memcpy(p,&me,8);p+=8;
      }
    }
  }
  *data=buf; *len=slen; return true;
}

static bool SaveReadBlockEnergy(World *world, const unsigned char *data, uint32_t len, void *ud) {
  (void)ud;
  if (len < 4) return false;
  const unsigned char *sp=data,*se=data+len;
  uint32_t esc=0; memcpy(&esc,sp,4); sp+=4;
  size_t rec32 = (size_t)BLOCK_ENERGY_STORAGES_MAX*16;
  size_t rec64 = (size_t)BLOCK_ENERGY_STORAGES_MAX*32;
  bool v10 = (len == 4 + esc * (16 + (uint32_t)rec64));
  bool v9  = (len == 4 + esc * (16 + (uint32_t)rec32));
  /* fallback: prefer v10 when ambiguous/unknown */
  if (!v10 && !v9) v10 = ((size_t)(se-sp) >= esc * (16 + rec64));
  for (uint32_t ei=0; ei<esc; ei++) {
    if ((size_t)(se-sp) < 16) return false;
    int32_t x,y,z,ec; memcpy(&x,sp,4);sp+=4; memcpy(&y,sp,4);sp+=4; memcpy(&z,sp,4);sp+=4; memcpy(&ec,sp,4);sp+=4;
    size_t recSize = v10 ? rec64 : rec32;
    if ((size_t)(se-sp) < recSize) return false;
    BlockState *st = World_EnsureBlockState(world,x,y,z);
    if (st) {
      st->energyCount = ec < BLOCK_ENERGY_STORAGES_MAX ? ec : BLOCK_ENERGY_STORAGES_MAX;
      for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) {
        if (v10) {
          memcpy(&st->energy[t].amount,sp,8);sp+=8; memcpy(&st->energy[t].capacity,sp,8);sp+=8;
          memcpy(&st->energy[t].maxReceive,sp,8);sp+=8; memcpy(&st->energy[t].maxExtract,sp,8);sp+=8;
        } else {
          uint32_t a=0,c=0,mr=0,me=0;
          memcpy(&a,sp,4);sp+=4; memcpy(&c,sp,4);sp+=4; memcpy(&mr,sp,4);sp+=4; memcpy(&me,sp,4);sp+=4;
          st->energy[t].amount=a; st->energy[t].capacity=c; st->energy[t].maxReceive=mr; st->energy[t].maxExtract=me;
        }
      }
    } else {
      if (world->pendingEnergyCount == world->pendingEnergyCap) {
        int nc = world->pendingEnergyCap==0 ? 16 : world->pendingEnergyCap*2;
        PendingEnergyState *np = realloc(world->pendingEnergy, (size_t)nc*sizeof(PendingEnergyState));
        if (np) { world->pendingEnergy=np; world->pendingEnergyCap=nc; }
      }
      if (world->pendingEnergyCount < world->pendingEnergyCap) {
        PendingEnergyState *ps = &world->pendingEnergy[world->pendingEnergyCount++];
        ps->x=x; ps->y=y; ps->z=z; ps->energyCount=(int16_t)(ec < BLOCK_ENERGY_STORAGES_MAX ? ec : BLOCK_ENERGY_STORAGES_MAX);
        for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) {
          if (v10) {
            memcpy(&ps->energy[t].amount,sp,8);sp+=8; memcpy(&ps->energy[t].capacity,sp,8);sp+=8;
            memcpy(&ps->energy[t].maxReceive,sp,8);sp+=8; memcpy(&ps->energy[t].maxExtract,sp,8);sp+=8;
          } else {
            uint32_t a=0,c=0,mr=0,me=0;
            memcpy(&a,sp,4);sp+=4; memcpy(&c,sp,4);sp+=4; memcpy(&mr,sp,4);sp+=4; memcpy(&me,sp,4);sp+=4;
            ps->energy[t].amount=a; ps->energy[t].capacity=c; ps->energy[t].maxReceive=mr; ps->energy[t].maxExtract=me;
          }
        }
      } else {
        sp += recSize;
      }
    }
  }
  return true;
}

static void World_ApplyPendingFluids(World *world) {
  if (!world->pendingFluids || world->pendingFluidCount <= 0) return;
  int remain = 0;
  for (int i=0;i<world->pendingFluidCount;i++) {
    PendingFluidState *ps = &world->pendingFluids[i];
    BlockState *st = World_EnsureBlockState(world, ps->x,ps->y,ps->z);
    if (st) {
      st->fluidCount = ps->fluidCount;
      for (int t=0;t<BLOCK_FLUID_TANKS_MAX;t++) st->fluids[t] = ps->fluids[t];
    } else {
      if (remain != i) world->pendingFluids[remain] = *ps;
      remain++;
    }
  }
  world->pendingFluidCount = remain;
  if (remain == 0) { free(world->pendingFluids); world->pendingFluids=NULL; world->pendingFluidCap=0; }
}

static void World_ApplyPendingEnergy(World *world) {
  if (!world->pendingEnergy || world->pendingEnergyCount <= 0) return;
  int remain = 0;
  for (int i=0;i<world->pendingEnergyCount;i++) {
    PendingEnergyState *ps = &world->pendingEnergy[i];
    BlockState *st = World_EnsureBlockState(world, ps->x,ps->y,ps->z);
    if (st) {
      st->energyCount = ps->energyCount;
      for (int t=0;t<BLOCK_ENERGY_STORAGES_MAX;t++) st->energy[t] = ps->energy[t];
    } else {
      if (remain != i) world->pendingEnergy[remain] = *ps;
      remain++;
    }
  }
  world->pendingEnergyCount = remain;
  if (remain == 0) { free(world->pendingEnergy); world->pendingEnergy=NULL; world->pendingEnergyCap=0; }
}

static void World_ApplyPendingBlockStates(World *world) {
  if (!world->pendingBlockStates || world->pendingBlockStateCount <= 0) return;
  int remain = 0;
  for (int i=0;i<world->pendingBlockStateCount;i++) {
    PendingBlockState *ps = &world->pendingBlockStates[i];
    BlockState *st = World_EnsureBlockState(world, ps->x,ps->y,ps->z);
    if (st) {
      st->progress = ps->progress;
      for (int s=0;s<ps->slotCount;s++) BlockState_AddSlot(st, ps->slots[s].id, ps->slots[s].count);
      int kc = ps->kvCount < BLOCK_KV_MAX ? ps->kvCount : BLOCK_KV_MAX;
      st->kvCount = kc;
      for (int k=0;k<kc;k++) st->kv[k] = ps->kv[k];
      BlockId loadId = (BlockId)World_GetBlock(world, ps->x,ps->y,ps->z);
      BlockType *loadBt = Block_GetType(loadId);
      if (loadBt && loadBt->onLoad) loadBt->onLoad(world, ps->x,ps->y,ps->z, loadId, st, ps->schemaVersion);
      World_EnsureBlockRuntimeState(world, ps->x, ps->y, ps->z, loadId);
      World_MarkDirty(world, ps->x,ps->y,ps->z);
      free(ps->slots);
      ps->slots = NULL;
    } else {
      if (remain != i) world->pendingBlockStates[remain] = *ps;
      remain++;
    }
  }
  world->pendingBlockStateCount = remain;
  if (remain == 0) { free(world->pendingBlockStates); world->pendingBlockStates=NULL; world->pendingBlockStateCap=0; }
}

static void World_InitSaveSections(void) {
  gSaveSectionCount = 0;
  World_RegisterSaveSection(SAVE_SECTION_BLOCK_FLUIDS, SaveWriteBlockFluids, SaveReadBlockFluids, NULL);
  World_RegisterSaveSection(SAVE_SECTION_BLOCK_ENERGY, SaveWriteBlockEnergy, SaveReadBlockEnergy, NULL);
}

bool World_RegisterSaveSection(uint32_t type, WorldSaveSectionWriteFn write, WorldSaveSectionReadFn read, void *ud) {
  if (type == 0 || gSaveSectionCount >= MAX_SAVE_SECTIONS) return false;
  for (int i=0;i<gSaveSectionCount;i++) if (gSaveSections[i].type == type) { gSaveSections[i]=(SaveSectionDef){type,write,read,ud}; return true; }
  gSaveSections[gSaveSectionCount++] = (SaveSectionDef){type,write,read,ud};
  return true;
}
#define SAVE_HEADER_SIZE (8 + 4 + 4)
#define SAVE_RECORD_SIZE_V4 (4 + 4 + 4 + 2)
#define SAVE_PLAYER_SIZE (4 * 5)
#define SAVE_ITEM_SIZE_V4 (2 + 1)

typedef struct {
  int32_t x, y, z;
  int32_t progress;
  int32_t slotCount;
  ItemStack *slots;
  int32_t kvCount;
  BlockKV kv[BLOCK_KV_MAX];
  int32_t schemaVersion;
} StateRec;

static bool WriteStr(FILE *f, const char *s) {
  if (s == NULL)
    s = "";
  uint16_t len = (uint16_t)strlen(s);
  return fwrite(&len, 2, 1, f) == 1 && fwrite(s, 1, len, f) == len;
}

static bool ReadStr(const unsigned char **pp, const unsigned char *end,
                    char *out, size_t cap) {
  const unsigned char *p = *pp;
  if (p > end || (size_t)(end - p) < 2)
    return false;
  uint16_t len = 0;
  memcpy(&len, p, 2);
  p += 2;
  if (p > end || (size_t)(end - p) < len)
    return false;
  size_t n = len < cap - 1 ? len : cap - 1;
  if (n > 0)
    memcpy(out, p, n);
  out[n] = 0;
  p += len;
  *pp = p;
  return true;
}

static bool WriteStack(FILE *f, const ItemStack *s) {
  const char *name =
      (s != NULL && s->id != ITEM_NONE) ? Item_Get(s->id)->name : "";
  uint8_t count = (s != NULL) ? s->count : 0;
  const char *fname = (s && s->fluidId!=0) ? Fluid_Get(s->fluidId)->name : "";
  uint32_t famt = s ? s->fluidAmount : 0;
  return WriteStr(f, name) && fwrite(&count, 1, 1, f) == 1 && WriteStr(f, fname) && fwrite(&famt,4,1,f)==1;
}

static bool ReadStackV4(const unsigned char **pp, const unsigned char *end,
                        ItemStack *s) {
  const unsigned char *p = *pp;
  if ((size_t)(end - p) < SAVE_ITEM_SIZE_V4)
    return false;
  uint16_t id;
  uint8_t count;
  memcpy(&id, p, 2);
  p += 2;
  count = *p;
  p += 1;
  s->id = id;
  s->count = count;
  s->fluidId = 0;
  s->fluidAmount = 0;
  *pp = p;
  return true;
}

static bool ReadStackV7(const unsigned char **pp, const unsigned char *end,
                       ItemStack *s) {
  char name[64];
  if (!ReadStr(pp, end, name, sizeof(name))) return false;
  if ((size_t)(end - *pp) < 1) return false;
  uint8_t count = **pp; (*pp)++;
  s->id = name[0] ? Item_FromName(name) : ITEM_NONE;
  s->count = (s->id == ITEM_NONE) ? 0 : count;
  s->fluidId = 0; s->fluidAmount = 0;
  return true;
}

static bool ReadStack(const unsigned char **pp, const unsigned char *end,
                      ItemStack *s) {
  char name[64];
  if (!ReadStr(pp, end, name, sizeof(name)))
    return false;
  if ((size_t)(end - *pp) < 1)
    return false;
  uint8_t count = **pp;
  (*pp)++;
  char fname[64] = {0};
  uint32_t famt = 0;
  if (!ReadStr(pp, end, fname, sizeof(fname))) return false;
  if ((size_t)(end - *pp) < 4) return false;
  memcpy(&famt, *pp, 4); (*pp)+=4;
  s->id = name[0] ? Item_FromName(name) : ITEM_NONE;
  s->count = (s->id == ITEM_NONE) ? 0 : count;
  s->fluidId = (fname[0] && s->id!=ITEM_NONE) ? Fluid_FromName(fname) : 0;
  s->fluidAmount = (s->fluidId!=0) ? famt : 0;
  return true;
}

bool World_Save(World *world, Vector3 playerPos, float yaw, float pitch,
                const char *path, const ItemStack *mainInv, int mainInvCount,
                const ItemStack *craftInv, int craftInvCount,
                const ItemStack *cursor, int hotbarSlot) {
  char tmpPath[512];
  snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", path);

  WORLD_LOCK(world);
  FILE *f = fopen(tmpPath, "wb");
  if (f == NULL) {
    WORLD_UNLOCK(world);
    return false;
  }

  bool ok = true;
  uint32_t version = SAVE_VERSION;
  uint32_t editCount = (uint32_t)world->editCount;

  ok = ok && fwrite(SAVE_MAGIC, 1, 8, f) == 8;
  ok = ok && fwrite(&version, 4, 1, f) == 1;
  ok = ok && fwrite(&editCount, 4, 1, f) == 1;

  for (int i = 0; ok && i < world->editCount; i++) {
    int32_t x = world->edits[i].x;
    int32_t y = world->edits[i].y;
    int32_t z = world->edits[i].z;
    BlockType *bt = Block_GetType(world->edits[i].id);
    const char *name = (bt != NULL && bt->name != NULL) ? bt->name : "Air";
    ok = ok && fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
         fwrite(&z, 4, 1, f) == 1 && WriteStr(f, name);
  }

  float pos[5] = {playerPos.x, playerPos.y, playerPos.z, yaw, pitch};
  ok = ok && fwrite(pos, 4, 5, f) == 5;

  int32_t mic = mainInvCount, cic = craftInvCount, hs = hotbarSlot;
  ok = ok && fwrite(&mic, 4, 1, f) == 1 && fwrite(&cic, 4, 1, f) == 1;
  for (int i = 0; ok && i < mainInvCount; i++)
    ok = ok && WriteStack(f, &mainInv[i]);
  for (int i = 0; ok && i < craftInvCount; i++)
    ok = ok && WriteStack(f, &craftInv[i]);
  ItemStack emptyCursor = {0};
  ok = ok && WriteStack(f, cursor != NULL ? cursor : &emptyCursor);
  ok = ok && fwrite(&hs, 4, 1, f) == 1;

  uint32_t stateCount = 0;
  size_t perChunk = (size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE;
  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->states == NULL)
      continue;
    for (size_t k = 0; k < perChunk; k++)
      if (c->states[k] != NULL)
        stateCount++;
  }
  ok = ok && fwrite(&stateCount, 4, 1, f) == 1;

  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->states == NULL)
      continue;
    for (size_t k = 0; ok && k < perChunk; k++) {
      BlockState *st = c->states[k];
      if (st == NULL)
        continue;
      int lx = (int)(k / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
      int ly = (int)((k / CHUNK_SIZE) % WORLD_HEIGHT);
      int lz = (int)(k % CHUNK_SIZE);
      int32_t x = c->chunkX * CHUNK_SIZE + lx;
      int32_t y = ly + WORLD_HEIGHT_BASE;
      int32_t z = c->chunkZ * CHUNK_SIZE + lz;
      int32_t progress = st->progress;
      int32_t slotCount = st->slotCount;
      int32_t kvCount = st->kvCount;
      BlockId saveId = c->blocks[lx][ly][lz];
      BlockType *saveBt = Block_GetType(saveId);
      if (world->schedulingEnabled && saveBt->onSave != NULL) {
        saveBt->onSave(world, x, y, z, saveId, st);
        kvCount = st->kvCount;
      }
      int32_t schemaVersion = saveBt->schemaVersion;
      ok = ok && fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
           fwrite(&z, 4, 1, f) == 1 && fwrite(&progress, 4, 1, f) == 1 &&
           fwrite(&slotCount, 4, 1, f) == 1;
      for (int s = 0; ok && s < st->slotCount; s++)
        ok = ok && WriteStack(f, &st->slots[s]);
      ok = ok && fwrite(&kvCount, 4, 1, f) == 1;
      for (int k = 0; ok && k < st->kvCount; k++) {
        BlockKV *e = &st->kv[k];
        int32_t type = e->type, b = e->b;
        ok = ok && fwrite(e->key, 1, BLOCK_KV_KEY_MAX, f) == BLOCK_KV_KEY_MAX &&
             fwrite(&type, 4, 1, f) == 1 && fwrite(&e->i, 4, 1, f) == 1 &&
             fwrite(&e->f, 4, 1, f) == 1 && fwrite(&b, 4, 1, f) == 1 &&
             fwrite(e->s, 1, BLOCK_KV_STR_MAX, f) == BLOCK_KV_STR_MAX;
      }
      ok = ok && fwrite(&schemaVersion, 4, 1, f) == 1;
    }
  }

  uint32_t auxCount = 0;
  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->aux == NULL)
      continue;
    for (size_t k = 0; k < perChunk; k++)
      if (c->aux[k] != 0)
        auxCount++;
  }
  ok = ok && fwrite(&auxCount, 4, 1, f) == 1;
  for (int i = 0; ok && i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c == NULL || c->aux == NULL)
      continue;
    for (size_t k = 0; ok && k < perChunk; k++) {
      uint16_t aux = c->aux[k];
      if (aux == 0)
        continue;
      int lx = (int)(k / ((size_t)WORLD_HEIGHT * CHUNK_SIZE));
      int ly = (int)((k / CHUNK_SIZE) % WORLD_HEIGHT);
      int lz = (int)(k % CHUNK_SIZE);
      int32_t x = c->chunkX * CHUNK_SIZE + lx;
      int32_t y = ly + WORLD_HEIGHT_BASE;
      int32_t z = c->chunkZ * CHUNK_SIZE + lz;
      ok = ok && fwrite(&x, 4, 1, f) == 1 && fwrite(&y, 4, 1, f) == 1 &&
           fwrite(&z, 4, 1, f) == 1 && fwrite(&aux, 2, 1, f) == 1;
    }
  }
  uint32_t sectionCount = 0;
  unsigned char *sectionData[MAX_SAVE_SECTIONS] = {0};
  uint32_t sectionTypes[MAX_SAVE_SECTIONS] = {0};
  uint32_t sectionLens[MAX_SAVE_SECTIONS] = {0};
  for (int i=0;i<gSaveSectionCount && sectionCount < MAX_SAVE_SECTIONS;i++) {
    SaveSectionDef *sd=&gSaveSections[i];
    if (!sd->write) continue;
    uint32_t stype=sd->type, slen=0; unsigned char *sdata=NULL;
    if (!sd->write(world,&stype,&slen,&sdata,sd->ud)) { ok=false; break; }
    if (sdata && slen>0) {
      sectionTypes[sectionCount]=stype; sectionLens[sectionCount]=slen; sectionData[sectionCount]=sdata; sectionCount++;
    } else {
      free(sdata);
    }
  }
  ok = ok && fwrite(&sectionCount,4,1,f)==1;
  for (uint32_t si=0; ok && si<sectionCount; si++) {
    ok = ok && fwrite(&sectionTypes[si],4,1,f)==1 && fwrite(&sectionLens[si],4,1,f)==1 && fwrite(sectionData[si],1,sectionLens[si],f)==sectionLens[si];
  }
  for (uint32_t si=0; si<sectionCount; si++) free(sectionData[si]);

  fclose(f);
  WORLD_UNLOCK(world);

  if (!ok) {
    remove(tmpPath);
    return false;
  }
  if (!Platform_ReplaceFile(tmpPath, path)) {
    remove(tmpPath);
    return false;
  }
  return true;
}

bool World_Load(World *world, Vector3 *playerPos, float *yaw, float *pitch,
                const char *path, ItemStack *mainInv, int mainInvCount,
                ItemStack *craftInv, int craftInvCount, ItemStack *cursor,
                int *hotbarSlot) {
  FILE *f = fopen(path, "rb");
  if (f == NULL)
    return false;

  if (fseek(f, 0, SEEK_END) != 0) {
    fclose(f);
    return false;
  }
  long size = ftell(f);
  if (size < 0) {
    fclose(f);
    return false;
  }
  rewind(f);

  unsigned char *buf = malloc((size_t)size);
  if (buf == NULL) {
    fclose(f);
    return false;
  }
  if (fread(buf, 1, (size_t)size, f) != (size_t)size) {
    free(buf);
    fclose(f);
    return false;
  }
  fclose(f);

  bool ok = true;
  const unsigned char *p = buf;
  const unsigned char *end = buf + size;

  ok = ok && size >= SAVE_HEADER_SIZE;
  ok = ok && memcmp(p, SAVE_MAGIC, 8) == 0;
  p += 8;

  uint32_t version = 0, editCount = 0;
  if (ok) {
    memcpy(&version, p, 4);
    p += 4;
  }
  if (ok) {
    memcpy(&editCount, p, 4);
    p += 4;
  }
  ok = ok && version >= 1 && version <= SAVE_VERSION;
  if (version <= 4)
    ok = ok && (size_t)(end - p) >=
                   (size_t)editCount * SAVE_RECORD_SIZE_V4 + SAVE_PLAYER_SIZE;

  Edit *edits = NULL;
  if (ok && editCount > 0) {
    edits = malloc((size_t)editCount * sizeof(Edit));
    ok = edits != NULL;
  }

  for (uint32_t i = 0; ok && i < editCount; i++) {
    int32_t xx = 0, yy = 0, zz = 0;
    if (p > end || (size_t)(end - p) < 12) {
      ok = false;
      break;
    }
    memcpy(&xx, p, 4);
    p += 4;
    memcpy(&yy, p, 4);
    p += 4;
    memcpy(&zz, p, 4);
    p += 4;
    edits[i].x = xx;
    edits[i].y = yy;
    edits[i].z = zz;
    if (version >= 5) {
      char bname[64];
      ok = ReadStr(&p, end, bname, sizeof(bname));
      edits[i].id = ok ? Block_FromName(bname) : BLOCK_AIR;
    } else {
      uint16_t bid = 0;
      if ((size_t)(end - p) < 2) {
        ok = false;
        break;
      }
      memcpy(&bid, p, 2);
      p += 2;
      edits[i].id = (BlockId)bid;
    }
  }

  float pos[5] = {0};
  if (ok && (size_t)(end - p) >= SAVE_PLAYER_SIZE) {
    memcpy(pos, p, SAVE_PLAYER_SIZE);
    p += SAVE_PLAYER_SIZE;
  } else
    ok = false;

  if (ok && version == 1) {
    ok = ok && p == end;
  }

  StateRec *states = NULL;
  uint32_t stateCount = 0;

  typedef struct {
    int32_t x, y, z;
    uint16_t aux;
  } AuxRec;

  AuxRec *auxRecs = NULL;
  uint32_t auxCount = 0;
  uint32_t pendingSectionCount = 0;
  uint32_t pendingTypes[16] = {0};
  uint32_t pendingLens[16] = {0};
  const unsigned char *pendingData[16] = {0};

  if (ok && version >= 2) {
    int32_t mic = 0, cic = 0;
    if ((size_t)(end - p) >= 8) {
      memcpy(&mic, p, 4);
      p += 4;
      memcpy(&cic, p, 4);
      p += 4;
    } else
      ok = false;

    bool (*readS)(const unsigned char **, const unsigned char *, ItemStack *) =
        (version >= 8) ? ReadStack : (version >= 5 ? ReadStackV7 : ReadStackV4);
    int readMain = mic < mainInvCount ? mic : mainInvCount;
    for (int i = 0; ok && i < mic; i++) {
      ItemStack tmp;
      if (!readS(&p, end, &tmp)) {
        ok = false;
        break;
      }
      if (i < readMain && mainInv != NULL)
        mainInv[i] = tmp;
    }
    int readCraft = cic < craftInvCount ? cic : craftInvCount;
    for (int i = 0; ok && i < cic; i++) {
      ItemStack tmp;
      if (!readS(&p, end, &tmp)) {
        ok = false;
        break;
      }
      if (i < readCraft && craftInv != NULL)
        craftInv[i] = tmp;
    }
    if (ok) {
      ItemStack tmp;
      if (readS(&p, end, &tmp)) {
        if (cursor != NULL)
          *cursor = tmp;
      } else
        ok = false;
    }
    if (ok && (size_t)(end - p) >= 4) {
      int32_t hs;
      memcpy(&hs, p, 4);
      p += 4;
      if (hotbarSlot != NULL) {
        if (hs < 0) hs = 0;
        if (hs > 8) hs = 8;
        *hotbarSlot = hs;
      }
    } else
      ok = false;

    if (ok && (size_t)(end - p) >= 4) {
      memcpy(&stateCount, p, 4);
      p += 4;
    } else
      ok = false;

    if (ok && stateCount > 0) {
      states = calloc(stateCount, sizeof(StateRec));
      ok = states != NULL;
    }
    for (uint32_t i = 0; ok && i < stateCount; i++) {
      if ((size_t)(end - p) < 20) {
        ok = false;
        break;
      }
      memcpy(&states[i].x, p, 4);
      p += 4;
      memcpy(&states[i].y, p, 4);
      p += 4;
      memcpy(&states[i].z, p, 4);
      p += 4;
      memcpy(&states[i].progress, p, 4);
      p += 4;
      memcpy(&states[i].slotCount, p, 4);
      p += 4;
      if (states[i].slotCount < 0) {
        ok = false;
        break;
      }
      if (states[i].slotCount > 0) {
        states[i].slots =
            calloc((size_t)states[i].slotCount, sizeof(ItemStack));
        if (states[i].slots == NULL) {
          ok = false;
          break;
        }
        for (int s = 0; ok && s < states[i].slotCount; s++)
          ok = readS(&p, end, &states[i].slots[s]);
      }
      if (ok && version >= 3) {
        if ((size_t)(end - p) < 4) {
          ok = false;
          break;
        }
        memcpy(&states[i].kvCount, p, 4);
        p += 4;
        if (states[i].kvCount < 0 || states[i].kvCount > BLOCK_KV_MAX) {
          ok = false;
          break;
        }
        for (int k = 0; ok && k < states[i].kvCount; k++) {
          BlockKV *e = &states[i].kv[k];
          int32_t type = 0, b = 0;
          if ((size_t)(end - p) <
              BLOCK_KV_KEY_MAX + 4 + 4 + 4 + 4 + BLOCK_KV_STR_MAX) {
            ok = false;
            break;
          }
          memcpy(e->key, p, BLOCK_KV_KEY_MAX);
          p += BLOCK_KV_KEY_MAX;
          e->key[BLOCK_KV_KEY_MAX - 1] = '\0';
          memcpy(&type, p, 4);
          p += 4;
          memcpy(&e->i, p, 4);
          p += 4;
          memcpy(&e->f, p, 4);
          p += 4;
          memcpy(&b, p, 4);
          p += 4;
          memcpy(e->s, p, BLOCK_KV_STR_MAX);
          p += BLOCK_KV_STR_MAX;
          e->s[BLOCK_KV_STR_MAX - 1] = '\0';
          e->type = type;
          e->b = b;
        }
      }
      if (ok && version >= 4) {
        if ((size_t)(end - p) < 4) {
          ok = false;
          break;
        }
        memcpy(&states[i].schemaVersion, p, 4);
        p += 4;
      }
    }
  if (ok && version >= 6) {
      if ((size_t)(end - p) < 4)
        ok = false;
      else {
        memcpy(&auxCount, p, 4);
        p += 4;
      }
      if (ok && auxCount > 0) {
        auxRecs = calloc(auxCount, sizeof(AuxRec));
        ok = auxRecs != NULL;
      }
      for (uint32_t i = 0; ok && i < auxCount; i++) {
        if ((size_t)(end - p) < 14) {
          ok = false;
          break;
        }
        memcpy(&auxRecs[i].x, p, 4);
        p += 4;
        memcpy(&auxRecs[i].y, p, 4);
        p += 4;
        memcpy(&auxRecs[i].z, p, 4);
        p += 4;
        memcpy(&auxRecs[i].aux, p, 2);
        p += 2;
      }
      if (ok && (size_t)(end - p) >= 4) {
        uint32_t sectionCount = 0;
        memcpy(&sectionCount, p, 4);
        p += 4;
        for (uint32_t si = 0; ok && si < sectionCount; si++) {
          if ((size_t)(end - p) < 8) { ok = false; break; }
          uint32_t stype = 0, slen = 0;
          memcpy(&stype, p, 4); p += 4;
          memcpy(&slen, p, 4); p += 4;
          if ((size_t)(end - p) < slen) { ok = false; break; }
          if (pendingSectionCount < 16) {
            pendingTypes[pendingSectionCount]=stype; pendingLens[pendingSectionCount]=slen; pendingData[pendingSectionCount]=p; pendingSectionCount++;
          }
          p += slen;
        }
      }
    }
    if (ok)
      ok = ok && p == end;
  }

  if (!ok) {
    for (uint32_t i = 0; i < stateCount; i++)
      free(states[i].slots);
    free(states);
    free(auxRecs);
    free(edits);
    free(buf);
    return false;
  }

  bool prevScheduling = world->schedulingEnabled;
  world->schedulingEnabled = false;
  for (uint32_t i = 0; i < editCount; i++) {
    if (edits[i].id >= Block_Count())
      continue;
    World_SetBlock(world, edits[i].x, edits[i].y, edits[i].z, edits[i].id);
  }
  world->schedulingEnabled = prevScheduling;

  WORLD_LOCK(world);
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c != NULL && c->state == CHUNK_LOADED)
      SeedChunkTicksLocked(world, c);
  }
  WORLD_UNLOCK(world);

  for (uint32_t i = 0; i < stateCount; i++) {
    BlockState *st =
        World_EnsureBlockState(world, states[i].x, states[i].y, states[i].z);
    if (st != NULL) {
      st->progress = states[i].progress;
      for (int s = 0; s < states[i].slotCount; s++)
        BlockState_AddSlot(st, states[i].slots[s].id, states[i].slots[s].count);
      int kc =
          states[i].kvCount < BLOCK_KV_MAX ? states[i].kvCount : BLOCK_KV_MAX;
      st->kvCount = kc;
      for (int k = 0; k < kc; k++)
        st->kv[k] = states[i].kv[k];
      BlockId loadId =
          (BlockId)World_GetBlock(world, states[i].x, states[i].y, states[i].z);
      BlockType *loadBt = Block_GetType(loadId);
      if (loadBt->onLoad != NULL)
        loadBt->onLoad(world, states[i].x, states[i].y, states[i].z, loadId, st,
                       states[i].schemaVersion);
      World_EnsureBlockRuntimeState(world, states[i].x, states[i].y, states[i].z,
                                    loadId);
      World_MarkDirty(world, states[i].x, states[i].y, states[i].z);
    } else {
      if (world->pendingBlockStateCount == world->pendingBlockStateCap) {
        int nc = world->pendingBlockStateCap == 0 ? 16 : world->pendingBlockStateCap * 2;
        PendingBlockState *np = realloc(world->pendingBlockStates, (size_t)nc * sizeof(PendingBlockState));
        if (np) { world->pendingBlockStates = np; world->pendingBlockStateCap = nc; }
      }
      if (world->pendingBlockStateCount < world->pendingBlockStateCap) {
        PendingBlockState *ps = &world->pendingBlockStates[world->pendingBlockStateCount++];
        memset(ps, 0, sizeof(*ps));
        ps->x=states[i].x; ps->y=states[i].y; ps->z=states[i].z;
        ps->progress=states[i].progress; ps->slotCount=states[i].slotCount; ps->slots=states[i].slots; ps->kvCount=states[i].kvCount; ps->schemaVersion=states[i].schemaVersion;
        int kc = ps->kvCount < BLOCK_KV_MAX ? ps->kvCount : BLOCK_KV_MAX;
        for (int k=0;k<kc;k++) ps->kv[k]=states[i].kv[k];
        states[i].slots = NULL;
        continue;
      }
    }
    free(states[i].slots);
  }
  free(states);
  for (uint32_t i = 0; i < auxCount; i++)
    World_SetAux(world, auxRecs[i].x, auxRecs[i].y, auxRecs[i].z,
                 auxRecs[i].aux);
  free(auxRecs);
  for (uint32_t si=0; si<pendingSectionCount; si++) {
    SaveSectionDef *sd=NULL;
    for (int di=0; di<gSaveSectionCount; di++) if (gSaveSections[di].type==pendingTypes[si]) { sd=&gSaveSections[di]; break; }
    if (sd && sd->read) sd->read(world, pendingData[si], pendingLens[si], sd->ud);
  }
  World_ApplyPendingFluids(world);
  World_ApplyPendingEnergy(world);
  World_ApplyPendingBlockStates(world);
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (!c)
      continue;
    for (int lx = 0; lx < CHUNK_SIZE; lx++)
      for (int ly = 0; ly < WORLD_HEIGHT; ly++)
        for (int lz = 0; lz < CHUNK_SIZE; lz++) {
          BlockId bid = c->blocks[lx][ly][lz];
          if (bid == BLOCK_AIR)
            continue;
          int wx = c->chunkX * CHUNK_SIZE + lx;
          int wy = ly + WORLD_HEIGHT_BASE;
          int wz = c->chunkZ * CHUNK_SIZE + lz;
          World_EnsureBlockRuntimeState(world, wx, wy, wz, bid);
        }
  }

  if (playerPos != NULL)
    *playerPos = (Vector3){pos[0], pos[1], pos[2]};
  if (yaw != NULL)
    *yaw = pos[3];
  if (pitch != NULL)
    *pitch = pos[4];

  free(edits);
  free(buf);
  return true;
}

static void RecordEdit(World *world, int x, int y, int z, BlockId id) {
  world->editCounter++;
  for (int i = 0; i < world->editCount; i++) {
    Edit *e = &world->edits[i];
    if (e->x == x && e->y == y && e->z == z) {
      e->id = id;
      return;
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
}

static void BlockStateFree(BlockState *st) {
  if (st == NULL)
    return;
  free(st->slots);
  free(st);
}

static int BlockAtRel(const Chunk *nb[3][3], int rx, int iy, int rz) {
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

static bool SolidAt(const Chunk *nb[3][3], int rx, int iy, int rz) {
  return BlockAtRel(nb, rx, iy, rz) != 0;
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

static size_t BlockStateIndex(int lx, int ly, int lz) {
  return ((size_t)lx * WORLD_HEIGHT + (size_t)ly) * CHUNK_SIZE + (size_t)lz;
}

static void PushFace(Vector3 *vertices, Vector3 *normals, float *texcoords,
                     unsigned char *colors, int *vertCount, Vector3 bl,
                     Vector3 br, Vector3 tr, Vector3 tl, Vector3 norm,
                     FaceUV fuv, int aoBL, int aoBR, int aoTR, int aoTL,
                     float faceShade, int tint) {
  float aoShade[4] = {0.45f, 0.65f, 0.82f, 1.0f};

  Vector3 cornerPos[4] = {bl, br, tr, tl};
  float cornerUV[4][2] = {
      {fuv.u0, fuv.v1}, {fuv.u1, fuv.v1}, {fuv.u1, fuv.v0}, {fuv.u0, fuv.v0}};
  int cornerAO[4] = {aoBL, aoBR, aoTR, aoTL};
  unsigned char cornerCol[4];
  for (int i = 0; i < 4; i++) {
    cornerCol[i] = (unsigned char)(255.0f * faceShade * aoShade[cornerAO[i]] *
                                   (float)tint / 255.0f);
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
    colors[vc * 4 + 0] = cornerCol[c];
    colors[vc * 4 + 1] = cornerCol[c];
    colors[vc * 4 + 2] = cornerCol[c];
    colors[vc * 4 + 3] = 255;
    (*vertCount)++;
  }
}

static CompletedNode *BuildMeshData(Chunk *chunk, const Chunk *nb[3][3]) {
  int maxVerts = CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE * 36;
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
        bool faceTop =
            (iy == WORLD_HEIGHT - 1) || (BlockAtRel(nb, x, iy + 1, z) == 0);
        bool faceBottom =
            (y != WORLD_HEIGHT_BASE) && (BlockAtRel(nb, x, iy - 1, z) == 0);
        bool faceLeft = BlockAtRel(nb, x - 1, iy, z) == 0;
        bool faceRight = BlockAtRel(nb, x + 1, iy, z) == 0;
        bool faceFront = BlockAtRel(nb, x, iy, z + 1) == 0;
        bool faceBack = BlockAtRel(nb, x, iy, z - 1) == 0;

        int tint = 255;
        if (chunk->tint != NULL)
          tint = chunk->tint[((x * WORLD_HEIGHT) + iy) * CHUNK_SIZE + z];

        float fx = (float)gx;
        float fy = (float)y;
        float fz = (float)gz;

        int facing = 0;
        if (chunk->states != NULL) {
          BlockState *bst = chunk->states[BlockStateIndex(x, iy, z)];
          if (bst != NULL)
            facing = BlockState_GetInt(bst, BLOCK_FACING_KEY, 0);
        }
        facing = BlockFacing_Normalize(facing);

        int tfLeft = BlockFacing_TextureFace((BlockFacing)facing, 2);
        int tfRight = BlockFacing_TextureFace((BlockFacing)facing, 3);
        int tfFront = BlockFacing_TextureFace((BlockFacing)facing, 4);
        int tfBack = BlockFacing_TextureFace((BlockFacing)facing, 5);

        if (faceTop) {
          PushFace(vertices, normals, texcoords, colors, &vertCount,
                   (Vector3){fx, fy + 1.0f, fz + 1.0f},
                   (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f},
                   (Vector3){fx + 1.0f, fy + 1.0f, fz},
                   (Vector3){fx, fy + 1.0f, fz}, (Vector3){0, 1, 0},
                   Block_GetFaceUV(blockId, 0), AO_XZ(nb, x, iy + 1, z, -1, +1),
                   AO_XZ(nb, x, iy + 1, z, +1, +1),
                   AO_XZ(nb, x, iy + 1, z, +1, -1),
                   AO_XZ(nb, x, iy + 1, z, -1, -1), 1.0f, tint);
        }
        if (faceBottom) {
          PushFace(vertices, normals, texcoords, colors, &vertCount,
                   (Vector3){fx, fy, fz}, (Vector3){fx + 1.0f, fy, fz},
                   (Vector3){fx + 1.0f, fy, fz + 1.0f},
                   (Vector3){fx, fy, fz + 1.0f}, (Vector3){0, -1, 0},
                   Block_GetFaceUV(blockId, 1), AO_XZ(nb, x, iy - 1, z, -1, -1),
                   AO_XZ(nb, x, iy - 1, z, +1, -1),
                   AO_XZ(nb, x, iy - 1, z, +1, +1),
                   AO_XZ(nb, x, iy - 1, z, -1, +1), 0.5f, tint);
        }
        if (faceLeft) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx, fy, fz}, (Vector3){fx, fy, fz + 1.0f},
              (Vector3){fx, fy + 1.0f, fz + 1.0f}, (Vector3){fx, fy + 1.0f, fz},
              (Vector3){-1, 0, 0}, Block_GetFaceUV(blockId, tfLeft),
              AO_YZ(nb, x - 1, iy, z, -1, -1), AO_YZ(nb, x - 1, iy, z, -1, +1),
              AO_YZ(nb, x - 1, iy, z, +1, +1), AO_YZ(nb, x - 1, iy, z, +1, -1),
              0.72f, tint);
        }
        if (faceRight) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx + 1.0f, fy, fz + 1.0f}, (Vector3){fx + 1.0f, fy, fz},
              (Vector3){fx + 1.0f, fy + 1.0f, fz},
              (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f}, (Vector3){1, 0, 0},
              Block_GetFaceUV(blockId, tfRight),
              AO_YZ(nb, x + 1, iy, z, -1, +1), AO_YZ(nb, x + 1, iy, z, -1, -1),
              AO_YZ(nb, x + 1, iy, z, +1, -1), AO_YZ(nb, x + 1, iy, z, +1, +1),
              0.72f, tint);
        }
        if (faceFront) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx, fy, fz + 1.0f}, (Vector3){fx + 1.0f, fy, fz + 1.0f},
              (Vector3){fx + 1.0f, fy + 1.0f, fz + 1.0f},
              (Vector3){fx, fy + 1.0f, fz + 1.0f}, (Vector3){0, 0, 1},
              Block_GetFaceUV(blockId, tfFront),
              AO_XY(nb, x, iy, z + 1, -1, -1), AO_XY(nb, x, iy, z + 1, +1, -1),
              AO_XY(nb, x, iy, z + 1, +1, +1), AO_XY(nb, x, iy, z + 1, -1, +1),
              0.88f, tint);
        }
        if (faceBack) {
          PushFace(
              vertices, normals, texcoords, colors, &vertCount,
              (Vector3){fx + 1.0f, fy, fz}, (Vector3){fx, fy, fz},
              (Vector3){fx, fy + 1.0f, fz}, (Vector3){fx + 1.0f, fy + 1.0f, fz},
              (Vector3){0, 0, -1}, Block_GetFaceUV(blockId, tfBack),
              AO_XY(nb, x, iy, z - 1, +1, -1), AO_XY(nb, x, iy, z - 1, -1, -1),
              AO_XY(nb, x, iy, z - 1, -1, +1), AO_XY(nb, x, iy, z - 1, +1, +1),
              0.88f, tint);
        }
      }
    }
  }

  if (vertCount > 0) {
    vertices = realloc(vertices, (size_t)vertCount * sizeof(Vector3));
    normals = realloc(normals, (size_t)vertCount * sizeof(Vector3));
    texcoords = realloc(texcoords, (size_t)vertCount * 2 * sizeof(float));
    colors = realloc(colors, (size_t)vertCount * 4 * sizeof(unsigned char));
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
  for (int i = 0; i < world->editCount; i++) {
    Edit *e = &world->edits[i];
    if (ChunkCoord(e->x) == chunk->chunkX &&
        ChunkCoord(e->z) == chunk->chunkZ) {
      if (e->y < WORLD_HEIGHT_BASE || e->y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
        continue;
      chunk->blocks[LocalCoord(e->x)][e->y - WORLD_HEIGHT_BASE]
                   [LocalCoord(e->z)] = e->id;
    }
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

static void PlaceTrees(Chunk *chunk) {
  uint32_t h = NoiseHash(chunk->chunkX, chunk->chunkZ, 1337);
  if (h % 100 >= 55)
    return;

  int lx = 2 + (int)(h % (uint32_t)(CHUNK_SIZE - 4));
  int lz = 2 + (int)((h >> 8) % (uint32_t)(CHUNK_SIZE - 4));
  int gx = chunk->chunkX * CHUNK_SIZE + lx;
  int gz = chunk->chunkZ * CHUNK_SIZE + lz;
  int surface = SurfaceHeight(gx, gz);

  if ((BlockId)chunk->blocks[lx][surface - WORLD_HEIGHT_BASE][lz] !=
      Block_FromName("Grass"))
    return;

  int base = surface + 1 - WORLD_HEIGHT_BASE;
  int height = 4 + (int)((h >> 16) % 3);
  int top = base + height - 1;

  for (int k = 0; k < height; k++)
    TreeSet(chunk, lx, base + k, lz, Block_FromName("Oak Log"), false);

  for (int dy = -2; dy <= 1; dy++) {
    int ly = top + dy;
    int r = dy <= -1 ? 2 : 1;
    for (int dx = -r; dx <= r; dx++)
      for (int dz = -r; dz <= r; dz++) {
        if (dx == 0 && dz == 0 && dy < 1)
          continue;
        if (r == 2 && (dx == r || dx == -r) && (dz == r || dz == -r))
          continue;
        TreeSet(chunk, lx + dx, ly, lz + dz, Block_FromName("Oak Leaves"),
                true);
      }
  }
  TreeSet(chunk, lx, top + 1, lz, Block_FromName("Oak Leaves"), true);
}

static void GenerateTerrainInto(Chunk *chunk) {
  memset(chunk->blocks, 0, sizeof(chunk->blocks));
  for (int x = 0; x < CHUNK_SIZE; x++) {
    for (int z = 0; z < CHUNK_SIZE; z++) {
      int gx = chunk->chunkX * CHUNK_SIZE + x;
      int gz = chunk->chunkZ * CHUNK_SIZE + z;
      int surface = SurfaceHeight(gx, gz);
      int dirt = DirtDepth(gx, gz);

      for (int y = WORLD_HEIGHT_BASE; y <= surface; y++) {
        if (IsCave(gx, y, gz, surface))
          continue;

        BlockId id;
        if (y == surface)
          id = Block_FromName("Grass");
        else if (y > surface - dirt)
          id = Block_FromName("Dirt");
        else
          id = Block_FromName("Stone");

        chunk->blocks[x][y - WORLD_HEIGHT_BASE][z] = id;
      }
    }
  }

  PlaceTrees(chunk);
}

static void TerrainJob(World *world, int cx, int cz) {
  Chunk *tmp = calloc(1, sizeof(*tmp));
  if (tmp == NULL)
    return;
  tmp->chunkX = cx;
  tmp->chunkZ = cz;
  GenerateTerrainInto(tmp);

  WORLD_LOCK(world);
  ApplyEditsToChunk(world, tmp);
  Chunk *target = ChunkMap_Find(world, cx, cz);
  if (target != NULL && target->state == CHUNK_QUEUED) {
    memcpy(target->blocks, tmp->blocks, sizeof(target->blocks));
    target->state = CHUNK_TERRAIN_READY;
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
  }
  WORLD_UNLOCK(world);
  if (target != NULL) { World_ApplyPendingFluids(world); World_ApplyPendingEnergy(world); World_ApplyPendingBlockStates(world); }
  free(tmp);
}

static void MeshJob(World *world, int cx, int cz) {
  const Chunk *nbGrid[3][3] = {0};
  Chunk *pinned[9];
  int pinnedCount = 0;
  uint64_t version = 0;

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

  CompletedNode *node = BuildMeshData(chunk, nbGrid);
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

int World_GetBlock(World *world, int x, int y, int z) {
  if (y < WORLD_HEIGHT_BASE || y >= WORLD_HEIGHT_BASE + WORLD_HEIGHT)
    return 0;
  int cx = ChunkCoord(x);
  int cz = ChunkCoord(z);
  WORLD_LOCK(world);
  Chunk *chunk = ChunkMap_Find(world, cx, cz);
  int out = 0;
  if (chunk != NULL && chunk->state != CHUNK_QUEUED) {
    out = chunk->blocks[LocalCoord(x)][y - WORLD_HEIGHT_BASE][LocalCoord(z)];
  }
  WORLD_UNLOCK(world);
  return out;
}

static void World_ClearBlockStateLocked(Chunk *c, int lx, int ly, int lz) {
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
      c->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE, sizeof(BlockState *));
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
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    ok = BlockState_SetInt(c->states[idx], key, value);
  }
  WORLD_UNLOCK(world);
  return ok;
}

int32_t World_BlockStateGetInt(World *world, int x, int y, int z,
                               const char *key, int32_t fallback) {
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
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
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
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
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
        ok = true;
      }
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

int World_BlockStateSlotCount(World *world, int x, int y, int z) {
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
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    c->states[idx]->progress = progress;
    ok = true;
  }
  WORLD_UNLOCK(world);
  return ok;
}

int World_BlockStateGetProgress(World *world, int x, int y, int z) {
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

static bool BlockStateEnsureFluids(BlockState *st, int count) {
  if (st == NULL || count < 0 || count > BLOCK_FLUID_TANKS_MAX)
    return false;
  if (count > st->fluidCount)
    st->fluidCount = count;
  return true;
}

static bool BlockStateEnsureEnergy(BlockState *st, int count) {
  if (st == NULL || count < 0 || count > BLOCK_ENERGY_STORAGES_MAX)
    return false;
  if (count > st->energyCount)
    st->energyCount = count;
  return true;
}

bool World_BlockStateEnsureFluids(World *world, int x, int y, int z,
                                  int count) {
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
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
                              FluidStack *out, uint32_t *capacity) {
  if (out != NULL)
    *out = (FluidStack){0, 0};
  if (capacity != NULL)
    *capacity = 0;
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
                              FluidId id, uint32_t amount, uint32_t capacity) {
  if (tank < 0 || tank >= BLOCK_FLUID_TANKS_MAX)
    return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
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
    ok = true;
  }
  WORLD_UNLOCK(world);
  return ok;
}

uint32_t World_BlockStateAddFluid(World *world, int x, int y, int z, int tank,
                                  FluidId id, uint32_t amount) {
  if (id == FLUID_NONE || amount == 0 || tank < 0 ||
      tank >= BLOCK_FLUID_TANKS_MAX)
    return 0;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  uint32_t moved = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    BlockState *st = c->states[idx];
    BlockStateEnsureFluids(st, tank + 1);
    BlockFluidTank *t = &st->fluids[tank];
    if (t->capacity > 0 &&
        (t->id == FLUID_NONE || t->amount == 0 || t->id == id)) {
      uint32_t space = t->capacity > t->amount ? t->capacity - t->amount : 0;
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

uint32_t World_BlockStateRemoveFluid(World *world, int x, int y, int z,
                                     int tank, FluidId id, uint32_t amount) {
  if (amount == 0 || tank < 0 || tank >= BLOCK_FLUID_TANKS_MAX)
    return 0;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  uint32_t moved = 0;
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

bool World_BlockStateEnsureEnergy(World *world, int x, int y, int z, int count) {
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED) {
    if (c->states == NULL)
      c->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE, sizeof(BlockState *));
    if (c->states != NULL) {
      size_t idx = BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
      if (c->states[idx] == NULL) c->states[idx] = calloc(1, sizeof(BlockState));
      ok = BlockStateEnsureEnergy(c->states[idx], count);
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateGetEnergy(World *world, int x, int y, int z, int storage,
                               uint64_t *amount, uint64_t *capacity) {
  return World_BlockStateGetEnergyEx(world,x,y,z,storage,amount,capacity,NULL,NULL);
}

bool World_BlockStateGetEnergyEx(World *world, int x, int y, int z, int storage,
                                 uint64_t *amount, uint64_t *capacity,
                                 uint64_t *maxReceive, uint64_t *maxExtract) {
  if (amount) *amount = 0;
  if (capacity) *capacity = 0;
  if (maxReceive) *maxReceive = 0;
  if (maxExtract) *maxExtract = 0;
  if (storage < 0 || storage >= BLOCK_ENERGY_STORAGES_MAX) return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st && storage < st->energyCount) {
      if (amount) *amount = st->energy[storage].amount;
      if (capacity) *capacity = st->energy[storage].capacity;
      if (maxReceive) *maxReceive = st->energy[storage].maxReceive;
      if (maxExtract) *maxExtract = st->energy[storage].maxExtract;
      ok = true;
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateSetEnergyEx(World *world, int x, int y, int z, int storage,
                                 uint64_t amount, uint64_t capacity,
                                 uint64_t maxReceive, uint64_t maxExtract) {
  if (storage < 0 || storage >= BLOCK_ENERGY_STORAGES_MAX) return false;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  bool ok = false;
  if (c != NULL && c->state != CHUNK_QUEUED) {
    if (c->states == NULL)
      c->states = calloc((size_t)CHUNK_SIZE * WORLD_HEIGHT * CHUNK_SIZE, sizeof(BlockState *));
    if (c->states != NULL) {
      size_t idx = BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
      if (c->states[idx] == NULL) c->states[idx] = calloc(1, sizeof(BlockState));
      BlockState *st = c->states[idx];
      BlockStateEnsureEnergy(st, storage + 1);
      BlockEnergyStorage *e = &st->energy[storage];
      e->amount = amount;
      e->capacity = capacity;
      e->maxReceive = maxReceive;
      e->maxExtract = maxExtract;
      if (e->capacity > 0 && e->amount > e->capacity) e->amount = e->capacity;
      ok = true;
    }
  }
  WORLD_UNLOCK(world);
  return ok;
}

bool World_BlockStateSetEnergy(World *world, int x, int y, int z, int storage,
                               uint64_t amount, uint64_t capacity) {
  return World_BlockStateSetEnergyEx(world, x, y, z, storage, amount, capacity, 0, 0);
}

uint64_t World_BlockStateAddEnergyInternal(World *world, int x, int y, int z, int storage, uint64_t amount) {
  if (amount == 0 || storage < 0 || storage >= BLOCK_ENERGY_STORAGES_MAX) return 0;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  uint64_t moved = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st && storage < st->energyCount) {
      BlockEnergyStorage *e = &st->energy[storage];
      uint64_t space = e->capacity > e->amount ? e->capacity - e->amount : 0;
      moved = amount < space ? amount : space;
      if (e->maxReceive > 0 && moved > e->maxReceive) moved = e->maxReceive;
      e->amount += moved;
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

uint64_t World_BlockStateRemoveEnergyInternal(World *world, int x, int y, int z, int storage, uint64_t amount) {
  if (amount == 0 || storage < 0 || storage >= BLOCK_ENERGY_STORAGES_MAX) return 0;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  uint64_t moved = 0;
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    BlockState *st = c->states[BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z))];
    if (st && storage < st->energyCount) {
      BlockEnergyStorage *e = &st->energy[storage];
      moved = amount < e->amount ? amount : e->amount;
      if (e->maxExtract > 0 && moved > e->maxExtract) moved = e->maxExtract;
      e->amount -= moved;
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

uint64_t World_BlockStateTransferEnergyInternal(World *world, int sx, int sy, int sz,
                                                int sStorage, int dx, int dy, int dz,
                                                int dStorage, uint64_t amount) {
  if (amount == 0 || sStorage < 0 || dStorage < 0 ||
      sStorage >= BLOCK_ENERGY_STORAGES_MAX || dStorage >= BLOCK_ENERGY_STORAGES_MAX)
    return 0;
  WORLD_LOCK(world);
  Chunk *sc = ChunkMap_Find(world, ChunkCoord(sx), ChunkCoord(sz));
  Chunk *dc = ChunkMap_Find(world, ChunkCoord(dx), ChunkCoord(dz));
  uint64_t moved = 0;
  if (sc && dc && sc->state != CHUNK_QUEUED && dc->state != CHUNK_QUEUED &&
      sc->states && dc->states) {
    BlockState *ss = sc->states[BlockStateIndex(LocalCoord(sx), sy - WORLD_HEIGHT_BASE, LocalCoord(sz))];
    size_t didx = BlockStateIndex(LocalCoord(dx), dy - WORLD_HEIGHT_BASE, LocalCoord(dz));
    if (dc->states[didx] == NULL) dc->states[didx] = calloc(1, sizeof(BlockState));
    BlockState *ds = dc->states[didx];
    if (ss && ds && sStorage < ss->energyCount) {
      BlockStateEnsureEnergy(ds, dStorage + 1);
      BlockEnergyStorage *src = &ss->energy[sStorage];
      BlockEnergyStorage *dst = &ds->energy[dStorage];
      uint64_t srcAvail = src->amount;
      if (src->maxExtract > 0 && srcAvail > src->maxExtract) srcAvail = src->maxExtract;
      uint64_t space = dst->capacity > dst->amount ? dst->capacity - dst->amount : 0;
      if (dst->maxReceive > 0 && space > dst->maxReceive) space = dst->maxReceive;
      moved = amount < srcAvail ? amount : srcAvail;
      if (moved > space) moved = space;
      if (moved > 0) { src->amount -= moved; dst->amount += moved; }
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

static bool World_EnergyCanReceive(World *world, int x, int y, int z, int storage) {
  BlockId bid = (BlockId)World_GetBlock(world, x, y, z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  if (m != NULL) return storage >= 0 && storage < m->energyStorageCount && m->energyStorages[storage].input;
  if (bt == NULL) return false;
  for (int i = 0; i < bt->energyPortCount; i++) if (bt->energyPorts[i].storage == storage) return bt->energyPorts[i].canReceive;
  return false;
}

static bool World_EnergyCanExtract(World *world, int x, int y, int z, int storage) {
  BlockId bid = (BlockId)World_GetBlock(world, x, y, z);
  BlockType *bt = Block_GetType(bid);
  const MachineDef *m = (bt && bt->machine) ? Machine_Find(bt->machine) : NULL;
  if (m != NULL) return storage >= 0 && storage < m->energyStorageCount && m->energyStorages[storage].output;
  if (bt == NULL) return false;
  for (int i = 0; i < bt->energyPortCount; i++) if (bt->energyPorts[i].storage == storage) return bt->energyPorts[i].canExtract;
  return false;
}

uint64_t World_BlockStateAddEnergy(World *world, int x, int y, int z, int storage, uint64_t amount) {
  if (!World_EnergyCanReceive(world, x, y, z, storage)) return 0;
  return World_BlockStateAddEnergyInternal(world, x, y, z, storage, amount);
}

uint64_t World_BlockStateRemoveEnergy(World *world, int x, int y, int z, int storage, uint64_t amount) {
  if (!World_EnergyCanExtract(world, x, y, z, storage)) return 0;
  return World_BlockStateRemoveEnergyInternal(world, x, y, z, storage, amount);
}

uint64_t World_BlockStateTransferEnergy(World *world, int sx, int sy, int sz,
                                        int sStorage, int dx, int dy, int dz,
                                        int dStorage, uint64_t amount) {
  if (!World_EnergyCanExtract(world, sx, sy, sz, sStorage)) return 0;
  if (!World_EnergyCanReceive(world, dx, dy, dz, dStorage)) return 0;
  return World_BlockStateTransferEnergyInternal(world, sx, sy, sz, sStorage, dx, dy, dz, dStorage, amount);
}

uint32_t World_BlockStateTransferFluid(World *world, int sx, int sy, int sz,
                                       int sTank, int dx, int dy, int dz,
                                       int dTank, uint32_t amount) {
  if (amount == 0 || sTank < 0 || dTank < 0 || sTank >= BLOCK_FLUID_TANKS_MAX ||
      dTank >= BLOCK_FLUID_TANKS_MAX)
    return 0;
  WORLD_LOCK(world);
  Chunk *sc = ChunkMap_Find(world, ChunkCoord(sx), ChunkCoord(sz));
  Chunk *dc = ChunkMap_Find(world, ChunkCoord(dx), ChunkCoord(dz));
  uint32_t moved = 0;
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
        uint32_t space =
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
        }
      }
    }
  }
  WORLD_UNLOCK(world);
  return moved;
}

void World_BlockStateEdit(World *world, int x, int y, int z,
                          void (*fn)(BlockState *st, void *ud), void *ud) {
  if (fn == NULL)
    return;
  WORLD_LOCK(world);
  Chunk *c = ChunkMap_Find(world, ChunkCoord(x), ChunkCoord(z));
  if (c != NULL && c->state != CHUNK_QUEUED && c->states != NULL) {
    size_t idx =
        BlockStateIndex(LocalCoord(x), y - WORLD_HEIGHT_BASE, LocalCoord(z));
    if (c->states[idx] == NULL)
      c->states[idx] = calloc(1, sizeof(BlockState));
    fn(c->states[idx], ud);
  }
  WORLD_UNLOCK(world);
}

ItemStack *BlockState_AddSlot(BlockState *state, ItemId id, uint8_t count) {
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
  if (state == NULL || key == NULL || state->kvCount >= BLOCK_KV_MAX)
    return NULL;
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

bool BlockState_SetInt(BlockState *state, const char *key, int32_t value) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_INT;
  e->i = value;
  return true;
}

bool BlockState_SetFloat(BlockState *state, const char *key, float value) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_FLOAT;
  e->f = value;
  return true;
}

bool BlockState_SetBool(BlockState *state, const char *key, int value) {
  BlockKV *e = KVSlot(state, key);
  if (e == NULL)
    return false;
  e->type = BLOCK_KV_BOOL;
  e->b = value ? 1 : 0;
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
  if (c != NULL && c->state != CHUNK_QUEUED && c->tint != NULL) {
    c->tint[((LocalCoord(x) * WORLD_HEIGHT) + (y - WORLD_HEIGHT_BASE)) *
                CHUNK_SIZE +
            LocalCoord(z)] = tint;
    c->blockVersion++;
    QueueMesh(world, c);
  }
  WORLD_UNLOCK(world);
}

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

static void ChunkTickableAdd(Chunk *c, uint32_t key) {
  if (ChunkTickableFind(c, key) >= 0)
    return;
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

static void ChunkTickableRemove(Chunk *c, uint32_t key) {
  int i = ChunkTickableFind(c, key);
  if (i < 0)
    return;
  c->tickables[i] = c->tickables[--c->tickableCount];
}

static void ChunkTickableRebuild(Chunk *c) {
  c->tickableCount = 0;
  for (int x = 0; x < CHUNK_SIZE; x++)
    for (int iy = 0; iy < WORLD_HEIGHT; iy++)
      for (int z = 0; z < CHUNK_SIZE; z++)
        if (BlockIsTickable(c->blocks[x][iy][z]))
          ChunkTickableAdd(c, TickKey(x, iy, z));
}

static void ChunkTickableUpdate(Chunk *c, int lx, int iy, int lz, BlockId oldId,
                                BlockId newId) {
  bool was = BlockIsTickable(oldId), now = BlockIsTickable(newId);
  uint32_t key = TickKey(lx, iy, lz);
  if (was && !now)
    ChunkTickableRemove(c, key);
  else if (!was && now)
    ChunkTickableAdd(c, key);
}

typedef struct {
  int nx, ny, nz; 
  int sx, sy, sz; 
  BlockId nid;    
  BlockId srcid;  
  BlockNeighborFn fn;
} NeighborNotify;

void World_EnsureBlockRuntimeState(World *world, int x, int y, int z,
                                     BlockId id) {
  if (id == BLOCK_AIR)
    return;
  BlockType *bt = Block_GetType(id);
  const MachineDef *m =
      (bt != NULL && bt->machine != NULL) ? Machine_Find(bt->machine) : NULL;
  int ftc = m ? m->fluidTankCount : (bt ? bt->fluidPortCount : 0);
  if (ftc > 0) {
    if (ftc > BLOCK_FLUID_TANKS_MAX)
      ftc = BLOCK_FLUID_TANKS_MAX;
    FluidCapability fc = {world, x, y, z, ftc};
    FluidCap_Ensure(&fc, ftc);
    for (int t = 0; t < ftc; t++) {
      uint32_t cap =
          m && t < m->fluidTankCount
              ? m->fluidTanks[t].capacity
              : (t < bt->fluidPortCount ? bt->fluidPorts[t].capacity : 0);
      FluidStack fs;
      uint32_t cur = 0;
      if (cap > 0 && FluidCap_Get(&fc, t, &fs, &cur) && cur == 0)
        FluidCap_Set(&fc, t, fs.id, fs.amount, cap);
    }
  }
  int etc = m ? m->energyStorageCount : (bt ? bt->energyPortCount : 0);
  if (etc > 0) {
    if (etc > BLOCK_ENERGY_STORAGES_MAX)
      etc = BLOCK_ENERGY_STORAGES_MAX;
    EnergyCapability ec = {world, x, y, z, etc};
    EnergyCap_Ensure(&ec, etc);
    for (int e = 0; e < etc; e++) {
      uint64_t cap = 0, mr = 0, me = 0;
      if (m && e < m->energyStorageCount) {
        cap = m->energyStorages[e].capacity; mr = m->energyStorages[e].maxReceive; me = m->energyStorages[e].maxExtract;
        if (cap == 0) {
          cap = VoltageTier_EuPerTick((VoltageTier)m->voltageTier) * 32ull;
        }
      } else if (e < bt->energyPortCount) {
        cap = bt->energyPorts[e].capacity; mr = bt->energyPorts[e].maxReceive; me = bt->energyPorts[e].maxExtract;
      }
      uint64_t amount = 0, curCap = 0;
      if (cap > 0 && EnergyCap_Get(&ec, e, &amount, &curCap) && curCap == 0)
        EnergyCap_SetEx(&ec, e, amount, (uint64_t)cap, (uint64_t)mr, (uint64_t)me);
    }
  }
  if (m != NULL && m->slotCount > 0)
    World_BlockStateEnsureSlots(world, x, y, z, m->slotCount);
}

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
      ScheduleTickLocked(world, x, y, z, id, delay);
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
      if (nbt->tickOnNeighborChange && (nbt->tick != NULL || nbt->tickDef != NULL))
        ScheduleTickLocked(world, nx, ny, nz, nid, 1);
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

static void ScheduleTickLockedPrio(World *world, int x, int y, int z,
                                   BlockId type, uint32_t delay, int priority) {
  if (!world->schedulingEnabled)
    return;
  BlockType *bt = (type < MAX_BLOCK_TYPES) ? Block_GetType(type) : NULL;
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

static void ScheduleTickLocked(World *world, int x, int y, int z, BlockId type,
                               uint32_t delay) {
  ScheduleTickLockedPrio(world, x, y, z, type, delay, 0);
}

static void TickRemoveChunkLocked(World *world, int cx, int cz) {
  int w = 0;
  for (int i = 0; i < world->tickCount; i++) {
    ScheduledTick t = world->ticks[i];
    if (ChunkCoord(t.x) == cx && ChunkCoord(t.z) == cz)
      continue;
    world->ticks[w++] = t;
  }
  world->tickCount = w;
  for (int i = world->tickCount / 2 - 1; i >= 0; i--)
    TickSiftDown(world, i);
  TickSetRebuild(world);
}

static void SeedChunkTicksLocked(World *world, Chunk *chunk) {
  ChunkTickableRebuild(chunk);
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
          ScheduleTickLocked(world, baseX + x, iy + WORLD_HEIGHT_BASE,
                             baseZ + z, id, delay);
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
  ScheduleTickLocked(world, x, y, z, type, delayTicks);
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
  Chunk **snap = malloc(sizeof(Chunk *) * (size_t)cap);
  int cnt = 0;
  for (int i = 0; i < world->capacity; i++) {
    Chunk *c = world->table[i];
    if (c != NULL && c->state == CHUNK_LOADED && c->tickableCount > 0)
      snap[cnt++] = c;
  }
  WORLD_UNLOCK(world);
  if (snap == NULL)
    return;

  for (int i = 0; i < cnt; i++) {
    int cx = snap[i]->chunkX, cz = snap[i]->chunkZ;
    uint32_t rng = NoiseHash(cx, cz, (int)(now & 0x7fffffff));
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
  free(snap);
}

void World_Tick(World *world) {
  uint64_t now = world->tickTime;

  ScheduledTick *due = NULL;
  int dueCount = 0, dueCap = 0;

  WORLD_LOCK(world);
  while (world->tickCount > 0 && world->ticks[0].time <= now &&
         dueCount < MAX_SCHEDULED_PER_TICK) {
    ScheduledTick t = TickPopMinLocked(world);
    if (dueCount == dueCap) {
      int nc = dueCap == 0 ? 64 : dueCap * 2;
      ScheduledTick *nd = realloc(due, (size_t)nc * sizeof(ScheduledTick));
      if (nd == NULL)
        break;
      due = nd;
      dueCap = nc;
    }
    due[dueCount++] = t;
  }
  WORLD_UNLOCK(world);

  for (int i = 0; i < dueCount; i++) {
    ScheduledTick t = due[i];
    int cx = ChunkCoord(t.x), cz = ChunkCoord(t.z);
    int lx = LocalCoord(t.x), lz = LocalCoord(t.z);
    int ly = t.y - WORLD_HEIGHT_BASE;
    if (ly < 0 || ly >= WORLD_HEIGHT)
      continue;

    WORLD_LOCK(world);
    Chunk *c = ChunkMap_Find(world, cx, cz);
    bool ok = c != NULL && c->state != CHUNK_QUEUED &&
              c->blocks[lx][ly][lz] == t.type;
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
    if (fnDef != NULL)
      fnDef(world, t.x, t.y, t.z, (BlockId)t.type, now, fnDefData);
    else if (fn != NULL)
      fn(world, t.x, t.y, t.z, (BlockId)t.type, now);
    else
      continue;

    if (interval > 0) {
      WORLD_LOCK(world);
      Chunk *c2 = ChunkMap_Find(world, cx, cz);
      bool still = c2 != NULL && c2->state != CHUNK_QUEUED &&
                   c2->blocks[lx][ly][lz] == t.type;
      WORLD_UNLOCK(world);
      if (still)
        World_ScheduleTickFor(world, t.x, t.y, t.z, (BlockId)t.type, interval);
    }
  }

  free(due);
  RandomTickPass(world, now);
  if (world->postTickFn != NULL)
    world->postTickFn(world, now, world->postTickCtx);
  world->tickTime = now + 1;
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

  const int maxTicksPerFrame = 4;
  int n = 0;
  while (world->tickAccum >= TICK_DT && n < maxTicksPerFrame) {
    World_Tick(world);
    world->tickAccum -= TICK_DT;
    n++;
  }
  float cap = TICK_DT * (float)maxTicksPerFrame;
  if (world->tickAccum > cap)
    world->tickAccum = cap;
}

void World_Init(World *world) {
  memset(world, 0, sizeof(*world));
  World_InitSaveSections();
  world->render_distance = 4;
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

  for (int cx = -2; cx <= 2; cx++) {
    for (int cz = -2; cz <= 2; cz++) {
      EnqueueIfMissing(world, cx, cz);
    }
  }

  StreamFlush(world);
  DrainCompleted(world, INT_MAX);
  stream->syncFallback = false;

  if (PlatformThreadCreate(&stream->thread, WorkerMain, world)) {
    stream->threadStarted = true;
  } else {
    stream->syncFallback = true;
  }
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

int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outBlock,
                  Vector3 *outNormal) {
  int x = (int)floorf(origin.x);
  int y = (int)floorf(origin.y);
  int z = (int)floorf(origin.z);
  int px = x, py = y, pz = z;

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

  for (int i = 0; i < 30; i++) {
    if (World_GetBlock(world, x, y, z) != 0) {
      *outBlock = (Vector3){(float)x, (float)y, (float)z};
      *outNormal = (Vector3){(float)(px - x), (float)(py - y), (float)(pz - z)};
      return 1;
    }

    px = x;
    py = y;
    pz = z;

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
      for (size_t i = 0; i < n; i++)
        BlockStateFree(c->states[i]);
      free(c->states);
    }
    free(c);
  }
  for (int i=0;i<world->pendingBlockStateCount;i++) free(world->pendingBlockStates[i].slots);
  free(world->pendingBlockStates);
  free(world->table);
  free(world->drawList);
  free(world->edits);
  free(world->ticks);
  free(world->tickSet);
  free(world->tickSetOcc);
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
