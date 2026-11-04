#pragma once
#include "deps/raylib.h"
#include <stdint.h>
#include "block.h"

#define CHUNK_SIZE 16
#define WORLD_HEIGHT 256
#define WORLD_HEIGHT_BASE (-WORLD_HEIGHT / 2)

typedef struct {
    BlockId blocks[CHUNK_SIZE][WORLD_HEIGHT][CHUNK_SIZE];
    int chunkX;
    int chunkZ;
    Mesh mesh;
    Model model;
    bool modified;
} Chunk;

typedef struct {
    Chunk *chunks;
    int render_distance;
    int count;
} World;

void World_Init(World *world);
void World_Update(World *world, Vector3 playerPos);
void World_Draw(World *world, Camera3D camera);
void Chunk_GenerateMesh(World *world, Chunk *chunk);
int World_GetBlock(World *world, int x, int y, int z);
void World_SetBlock(World *world, int x, int y, int z, BlockId id);
int World_Raycast(World *world, Vector3 origin, Vector3 dir, Vector3 *outBlock, Vector3 *outNormal);
void World_Unload(World *world);
