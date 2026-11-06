#pragma once
#include "deps/raylib.h"
#include <stdint.h>
#include <stdbool.h>
#include "block.h"

#define CHUNK_SIZE 16
#define WORLD_HEIGHT 256
#define WORLD_HEIGHT_BASE (-WORLD_HEIGHT / 2)

typedef enum {
    CHUNK_QUEUED = 0,
    CHUNK_TERRAIN_READY,
    CHUNK_LOADED,
} ChunkState;

typedef struct {
    BlockId blocks[CHUNK_SIZE][WORLD_HEIGHT][CHUNK_SIZE];
    int chunkX;
    int chunkZ;
    Model model;
    uint64_t blockVersion;
    uint8_t state;
    bool meshQueued;
    bool meshing;
} Chunk;

typedef struct Edit {
    int x, y, z;
    BlockId id;
} Edit;

typedef struct {
    Chunk **table;
    int capacity;
    int count;
    int render_distance;
    Chunk **drawList;
    int drawCap;
    int lastPlayerCX;
    int lastPlayerCZ;
    bool hasPlayerChunk;
    Edit *edits;
    int editCount;
    int editCap;
    uint64_t editCounter;
    struct WorldStream *stream;
} World;

void World_Init(World *world);
void World_Update(World *world, Vector3 playerPos);
void World_Draw(World *world, Camera3D camera);
int World_GetBlock(World *world, int x, int y, int z);
void World_SetBlock(World *world, int x, int y, int z, BlockId id);
bool World_Save(World *world, Vector3 playerPos, float yaw, float pitch, const char *path);
bool World_Load(World *world, Vector3 *playerPos, float *yaw, float *pitch, const char *path);
int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outBlock, Vector3 *outNormal);
void World_Unload(World *world);
