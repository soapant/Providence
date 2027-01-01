#pragma once

#include "world.h"
#include "connectable_mesh.h"
#include "deps/stb_ds.h"
#include "recipes.h"
#include "capability.h"
#include "energy_tier.h"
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

#define WORLD_LOCK(w) PlatformMutexLock(&(w)->stream->mutex)
#define WORLD_UNLOCK(w) PlatformMutexUnlock(&(w)->stream->mutex)

uint32_t NoiseHash(uint64_t seed, int x, int y, int z);
int ChunkCoord(int v);
int LocalCoord(int v);
int ChunkMap_FindIndex(const World *world, int cx, int cz);
Chunk *ChunkMap_Find(const World *world, int cx, int cz);
int World_GetBlockNoLock(World *world, int x, int y, int z);
void ChunkMap_Grow(World *world);
void ChunkMap_Insert(World *world, Chunk *chunk);
void ChunkMap_RemoveAt(World *world, int idx);
size_t BlockStateIndex(int lx, int ly, int lz);
void BlockStateFree(BlockState *st);
bool BlockStateEnsureFluids(BlockState *st, int count);
bool BlockStateEnsureEnergy(BlockState *st, int count);
bool BlockStateEnsureKV(BlockState *st, int count);
void RecordEdit(World *world, int x, int y, int z, BlockId id);
void QueueMesh(World *world, Chunk *chunk);
void ChunkTickableRebuild(Chunk *c);
void ChunkTickableUpdate(Chunk *c, int lx, int ly, int lz, BlockId oldId,
                         BlockId newId);
void SeedChunkTicksLocked(World *world, Chunk *chunk);
void TickRemoveChunkLocked(World *world, int cx, int cz);
void TickRemoveChunksLocked(World *world, const Chunk *const *chunks,
                            int chunkCount);
void ScheduleTickLocked(World *world, int x, int y, int z, BlockId type,
                        uint32_t delayTicks);
void ScheduleTickLockedPrio(World *world, int x, int y, int z, BlockId type,
                            uint32_t delayTicks, int priority);
void World_ClearBlockStateLocked(Chunk *c, int lx, int ly, int lz);
void World_ApplyPendingFluids(World *world);
void World_ApplyPendingEnergy(World *world);
void World_ApplyPendingBlockStates(World *world);
void World_InitSaveSections(void);
bool World_BlockStateReadController(World *world, int x, int y, int z,
                                    int *outX, int *outY, int *outZ,
                                    int32_t *outCtrlId, int32_t *outFormed,
                                    int *outCtrlHasMarkers);
void World_EnsureChunkRuntimeStateLocked(Chunk *c);
void World_DetachChunkStatesLocked(World *world, Chunk *chunk);
void World_ReattachChunkStatesLocked(World *world, Chunk *chunk);
void World_DetachedStatesFreeLocked(World *world);
BlockState *World_FindDetachedStateLocked(World *world, int x, int y, int z,
                                          BlockId *outId);
bool World_DetachedStateExistsLocked(World *world, int x, int y, int z,
                                     BlockId id);
int BlockAtRel(const Chunk *nb[3][3], int rx, int iy, int rz);
void PushFace(Vector3 *vertices, Vector3 *normals, float *texcoords,
              unsigned char *colors, int *vertCount, Vector3 bl, Vector3 br,
              Vector3 tr, Vector3 tl, Vector3 norm, FaceUV fuv, int aoBL,
              int aoBR, int aoTR, int aoTL, float faceShade, int tint);
void PushFaceTinted(Vector3 *vertices, Vector3 *normals, float *texcoords,
                    unsigned char *colors, int *vertCount, Vector3 bl,
                    Vector3 br, Vector3 tr, Vector3 tl, Vector3 norm,
                    FaceUV fuv, int aoBL, int aoBR, int aoTR, int aoTL,
                    float faceShade, int tintR, int tintG, int tintB);
